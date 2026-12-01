// DirectWrite-backed system font database. Everything DirectWrite specific lives
// in this translation unit: the text layer only talks to
// platform/api/font_database.hpp, so a fontconfig or CoreText backend can answer
// the same three questions without touching FontManager.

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

/// Prefers the user's locale, then en-us, then whatever the font ships first.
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

/// Resolves the on-disk path of a font file. The reference key of a local font is
/// an opaque blob, so it is handed back to the loader that produced it instead of
/// being interpreted directly.
std::string filePathOf(IDWriteFontFile& file) {
    ComPtr<IDWriteFontFileLoader> loader;
    if (FAILED(file.GetLoader(loader.address())) || !loader) {
        return {};
    }
    ComPtr<IDWriteLocalFontFileLoader> localLoader;
    if (FAILED(loader->QueryInterface(__uuidof(IDWriteLocalFontFileLoader),
                                      reinterpret_cast<void**>(localLoader.address())))) {
        // Fonts served by a custom loader (app packages, in-memory streams) have
        // no path; they are not openable through the file based face cache.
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
    // A face normally maps to a single file; Type 1 pairs and bitmap fonts may
    // report several, and only the first one is a font FreeType can open.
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

/// Ordered preference lists per role. Candidates that are not installed are
/// dropped, so a role can legitimately end up empty.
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
        // UI CJK faces first: they are hinted for screen sizes, unlike the print
        // oriented Ming/Song faces that follow.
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
    // Preserve the platform preference order while dropping duplicates: several
    // candidate names can resolve to the same canonical family.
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

Result<std::vector<std::byte>> readFontFile(std::string_view utf8Path) {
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

    std::vector<std::byte> bytes(static_cast<std::size_t>(size.QuadPart));
    DWORD total = 0;
    while (total < bytes.size()) {
        DWORD read = 0;
        const DWORD chunk = static_cast<DWORD>(bytes.size() - total);
        if (!::ReadFile(file, bytes.data() + total, chunk, &read, nullptr) || read == 0) {
            ::CloseHandle(file);
            return Error{ErrorCode::IoError, "reading \"" + std::string(utf8Path) + "\" failed"};
        }
        total += read;
    }
    ::CloseHandle(file);
    return bytes;
}

} // namespace jewel::platform
