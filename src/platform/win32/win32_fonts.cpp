// // 基于 DirectWrite 的系统字体数据库。所有 DirectWrite 细节都留在此翻译单元：
// // 文本层只与 platform/api/font_database.hpp 对话，因此 fontconfig 或 CoreText
// // 后端无需修改 FontManager 就能回答同样三个问题。

#include <jewel/core/log.hpp>

#include <algorithm>
#include <dwrite.h>
#include <platform/api/font_database.hpp>
#include <platform/win32/win32_com.hpp>
#include <string>
#include <vector>

#include "win32_internal.hpp"

namespace jewel::platform::win32 {

namespace {

ComPtr<IDWriteFactory> createFactory() {
    ComPtr<IDWriteFactory> factory;
    if (FAILED(::DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
                                     __uuidof(IDWriteFactory),
                                     reinterpret_cast<IUnknown**>(factory.address())))) {
        return {};
    }
    return factory;
}

std::string nameAt(IDWriteLocalizedStrings& names, UINT32 index) {
    UINT32 length = 0;
    if (FAILED(names.GetStringLength(index, &length)) || length == 0) {
        return {};
    }
    std::wstring buffer(length + 1, L'\0');
    if (FAILED(names.GetString(index, buffer.data(), length + 1))) {
        return {};
    }
    return toUtf8(std::wstring_view(buffer.data(), length));
}

// // 优先用户区域设置，其次 en-us，最后使用字体自带的顺序。
std::string preferredName(IDWriteLocalizedStrings& names) {
    const UINT32 count = names.GetCount();
    if (count == 0) {
        return {};
    }
    UINT32 index = 0;
    BOOL exists = FALSE;
    wchar_t locale[LOCALE_NAME_MAX_LENGTH] = {};
    if (::GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH) > 0 &&
        SUCCEEDED(names.FindLocaleName(locale, &index, &exists)) && exists) {
        return nameAt(names, index);
    }
    if (SUCCEEDED(names.FindLocaleName(L"en-us", &index, &exists)) && exists) {
        return nameAt(names, index);
    }
    return nameAt(names, 0);
}

// // 解析字体文件的磁盘路径。本地字体的引用键是不透明二进制块，因此交回产生
// // 它的加载器处理，而不是直接解释。
std::string filePathOf(IDWriteFontFile& file) {
    ComPtr<IDWriteFontFileLoader> loader;
    if (FAILED(file.GetLoader(loader.address())) || !loader) {
        return {};
    }
    ComPtr<IDWriteLocalFontFileLoader> localLoader;
    if (FAILED(loader->QueryInterface(__uuidof(IDWriteLocalFontFileLoader),
                                      reinterpret_cast<void**>(localLoader.address())))) {
        // // 自定义加载器提供的字体（应用包、内存流）没有路径，无法通过基于文件的
        // // 字面缓存打开。
        return {};
    }

    const void* key = nullptr;
    UINT32 keySize = 0;
    if (FAILED(file.GetReferenceKey(&key, &keySize)) || key == nullptr || keySize == 0) {
        return {};
    }
    UINT32 length = 0;
    if (FAILED(localLoader->GetFilePathLengthFromKey(key, keySize, &length)) || length == 0) {
        return {};
    }
    std::wstring buffer(length + 1, L'\0');
    if (FAILED(localLoader->GetFilePathFromKey(key, keySize, buffer.data(), length + 1))) {
        return {};
    }
    return toUtf8(std::wstring_view(buffer.data(), length));
}

bool readFace(IDWriteFont& font, SystemFaceInfo& face) {
    face.weight = static_cast<std::uint16_t>(font.GetWeight());
    face.width = static_cast<std::uint16_t>(font.GetStretch());
    switch (font.GetStyle()) {
    case DWRITE_FONT_STYLE_ITALIC:
        face.italic = true;
        break;
    case DWRITE_FONT_STYLE_OBLIQUE:
        face.oblique = true;
        break;
    default:
        break;
    }

    ComPtr<IDWriteFontFace> fontFace;
    if (FAILED(font.CreateFontFace(fontFace.address()))) {
        return false;
    }
    UINT32 faceIndex = fontFace->GetIndex();
    face.file.faceIndex = faceIndex;

    UINT32 fileCount = 0;
    if (FAILED(fontFace->GetFiles(&fileCount, nullptr)) || fileCount == 0) {
        return false;
    }
    std::vector<IDWriteFontFile*> files(fileCount, nullptr);
    if (FAILED(fontFace->GetFiles(&fileCount, files.data()))) {
        return false;
    }
    // // 一个字面通常对应一个文件；Type 1 配对与位图字体可能报告多个文件，只有
    // // 第一个是 FreeType 能打开的字体。
    bool resolved = false;
    for (UINT32 i = 0; i < fileCount; ++i) {
        ComPtr<IDWriteFontFile> file;
        file.attach(files[i]);
        if (!file || resolved) {
            continue;
        }
        if (std::string path = filePathOf(*file); !path.empty()) {
            face.file.path = std::move(path);
            resolved = true;
        }
    }
    return resolved;
}

Result<SystemFamilyInfo> readFamily(IDWriteFontCollection& collection, UINT32 index) {
    ComPtr<IDWriteFontFamily> family;
    if (const HRESULT result = collection.GetFontFamily(index, family.address()); FAILED(result)) {
        return Error{ErrorCode::Internal,
                     "IDWriteFontCollection::GetFontFamily failed with " + hex(result)};
    }

    ComPtr<IDWriteLocalizedStrings> names;
    SystemFamilyInfo info;
    if (SUCCEEDED(family->GetFamilyNames(names.address()))) {
        info.name = preferredName(*names);
    }
    if (info.name.empty()) {
        return Error{ErrorCode::Internal, "a system font family has no usable name"};
    }

    const UINT32 fontCount = family->GetFontCount();
    for (UINT32 i = 0; i < fontCount; ++i) {
        ComPtr<IDWriteFont> font;
        if (FAILED(family->GetFont(i, font.address()))) {
            continue;
        }
        SystemFaceInfo face;
        if (!readFace(*font, face)) {
            continue;
        }
        info.faces.push_back(std::move(face));
    }
    return info;
}

Result<SystemFamilyInfo> lookup(std::string_view familyName) {
    const ComScope com;
    if (!com.usable()) {
        return Error{ErrorCode::Unsupported,
                     "COM is unavailable on this thread (" + hex(com.error()) + ")"};
    }
    ComPtr<IDWriteFactory> factory = createFactory();
    if (!factory) {
        return Error{ErrorCode::Unsupported, "DirectWrite is unavailable"};
    }
    ComPtr<IDWriteFontCollection> collection;
    if (const HRESULT result = factory->GetSystemFontCollection(collection.address());
        FAILED(result)) {
        return Error{ErrorCode::Unsupported,
                     "IDWriteFactory::GetSystemFontCollection failed with " + hex(result)};
    }

    const std::wstring wide = toUtf16(familyName);
    UINT32 index = 0;
    BOOL exists = FALSE;
    if (const HRESULT result = collection->FindFamilyName(wide.c_str(), &index, &exists);
        FAILED(result)) {
        return Error{ErrorCode::Internal,
                     "IDWriteFontCollection::FindFamilyName failed with " + hex(result)};
    }
    if (!exists) {
        return Error{ErrorCode::NotFound,
                     "font family \"" + std::string(familyName) + "\" is not installed"};
    }
    return readFamily(*collection, index);
}

// // 每个角色的有序偏好列表。未安装的候选会被丢弃，因此角色可以合法地为空。
std::vector<std::string> roleCandidates(FontRole role) {
    switch (role) {
    case FontRole::Ui:
        return {"Segoe UI Variable Text", "Segoe UI", "Tahoma", "Arial"};
    case FontRole::SansSerif:
        return {"Segoe UI", "Arial", "Tahoma", "Verdana"};
    case FontRole::Serif:
        return {"Cambria", "Times New Roman", "Georgia", "Constantia"};
    case FontRole::Monospace:
        return {"Cascadia Mono", "Consolas", "Courier New", "Lucida Console"};
    case FontRole::Cursive:
        return {"Segoe Script", "Segoe Print"};
    case FontRole::Fantasy:
        return {"Gabriola", "Ink Free"};
    case FontRole::Emoji:
        return {"Segoe UI Emoji", "Segoe UI Symbol"};
    case FontRole::Math:
        return {"Cambria Math", "Segoe UI"};
    case FontRole::Cjk:
        // // UI 中文字面优先：它们针对屏幕尺寸做了 hinting，不同于后面面向印刷的
        // // 明体/宋体。
        return {"Microsoft YaHei UI",
                "Microsoft YaHei",
                "Microsoft JhengHei UI",
                "Microsoft JhengHei",
                "Yu Gothic UI",
                "Meiryo UI",
                "Malgun Gothic",
                "SimSun"};
    case FontRole::Arabic:
        return {"Segoe UI", "Arial", "Tahoma", "Traditional Arabic"};
    case FontRole::Symbol:
        return {"Segoe UI Symbol", "Segoe MDL2 Assets", "Arial"};
    }
    return {};
}

std::vector<std::string> installedCandidates(const std::vector<std::string>& candidates) {
    std::vector<std::string> installed;
    for (const std::string& candidate : candidates) {
        if (const Result<SystemFamilyInfo> found = lookup(candidate); found) {
            installed.push_back(found.value().name);
        }
    }
    // // 保持平台偏好顺序并去重：多个候选名可能解析到同一个规范字族。
    installed.erase(std::unique(installed.begin(), installed.end()), installed.end());
    return installed;
}

} // namespace

std::vector<std::string> systemFontFamilyNames() {
    const ComScope com;
    if (!com.usable()) {
        log(LogLevel::Warning, "system font enumeration needs COM");
        return {};
    }
    ComPtr<IDWriteFactory> factory = createFactory();
    if (!factory) {
        return {};
    }
    ComPtr<IDWriteFontCollection> collection;
    if (FAILED(factory->GetSystemFontCollection(collection.address()))) {
        return {};
    }

    const UINT32 count = collection->GetFontFamilyCount();
    std::vector<std::string> names;
    names.reserve(count);
    for (UINT32 i = 0; i < count; ++i) {
        ComPtr<IDWriteFontFamily> family;
        ComPtr<IDWriteLocalizedStrings> localized;
        if (FAILED(collection->GetFontFamily(i, family.address())) ||
            FAILED(family->GetFamilyNames(localized.address()))) {
            continue;
        }
        if (std::string name = preferredName(*localized); !name.empty()) {
            names.push_back(std::move(name));
        }
    }
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    return names;
}

} // namespace jewel::platform::win32

namespace jewel::platform {

Result<SystemFamilyInfo> findSystemFontFamily(std::string_view familyName) {
    return win32::lookup(familyName);
}

std::vector<std::string> systemFontFamilyNames() {
    return win32::systemFontFamilyNames();
}

std::vector<std::string> systemFontCandidates(FontRole role) {
    return win32::installedCandidates(win32::roleCandidates(role));
}

Result<FontBytes> readFontFile(std::string_view utf8Path, bool installed) {
    const std::wstring path = win32::toUtf16(utf8Path);
    HANDLE file = ::CreateFileW(path.c_str(),
                                GENERIC_READ,
                                FILE_SHARE_READ,
                                nullptr,
                                OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
                                nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const std::string message = "cannot open \"" + std::string(utf8Path) + "\" (" +
                                    win32::hex(HRESULT_FROM_WIN32(::GetLastError())) + ")";
        log(LogLevel::Error, message);
        return Error{ErrorCode::IoError, message};
    }

    LARGE_INTEGER size{};
    if (!::GetFileSizeEx(file, &size) || size.QuadPart <= 0) {
        ::CloseHandle(file);
        return Error{ErrorCode::IoError, "\"" + std::string(utf8Path) + "\" is empty"};
    }
    if (size.QuadPart > 256LL * 1024 * 1024) {
        ::CloseHandle(file);
        return Error{ErrorCode::Unsupported,
                     "\"" + std::string(utf8Path) + "\" is larger than the 256 MiB font limit"};
    }

    const auto length = static_cast<std::size_t>(size.QuadPart);
    if (installed) {
        HANDLE mapping = ::CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (mapping != nullptr) {
            const auto* view = static_cast<const std::byte*>(
                ::MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, length));
            ::CloseHandle(mapping);
            if (view != nullptr) {
                ::CloseHandle(file);
                return FontBytes{std::shared_ptr<const std::byte[]>(view, [](const std::byte* data) {
                    ::UnmapViewOfFile(data);
                }), length};
            }
        }
        log(LogLevel::Warning, "cannot map installed font; reading a copy: " + std::string(utf8Path));
    }

    auto bytes = std::make_shared_for_overwrite<std::byte[]>(length);
    DWORD total = 0;
    while (total < length) {
        DWORD read = 0;
        const DWORD chunk = static_cast<DWORD>(length - total);
        if (!::ReadFile(file, bytes.get() + total, chunk, &read, nullptr) || read == 0) {
            ::CloseHandle(file);
            return Error{ErrorCode::IoError, "reading \"" + std::string(utf8Path) + "\" failed"};
        }
        total += read;
    }
    ::CloseHandle(file);
    return FontBytes{std::move(bytes), length};
}

} // namespace jewel::platform
