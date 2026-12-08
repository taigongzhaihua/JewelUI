#include "text/font_manager.hpp"

#include <jewel/core/log.hpp>

#include <algorithm>
#include <array>
#include <cstdio>
#include <utility>

#include "text/font_face.hpp"

namespace jewel::detail {

namespace {

constexpr std::size_t kMaxFamiliesPerRole = 3;

std::string asciiLower(std::string_view text) {
    std::string lowered(text);
    std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char character) {
        return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a')
                                                    : static_cast<char>(character);
    });
    return lowered;
}

std::string fileStem(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\");
    std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    if (const std::size_t dot = name.find_last_of('.'); dot != std::string::npos) {
        name.resize(dot);
    }
    return name;
}

platform::FontRole roleOf(GenericFamily kind) {
    switch (kind) {
    case GenericFamily::SansSerif:
        return platform::FontRole::SansSerif;
    case GenericFamily::Serif:
        return platform::FontRole::Serif;
    case GenericFamily::Monospace:
        return platform::FontRole::Monospace;
    case GenericFamily::Cursive:
        return platform::FontRole::Cursive;
    case GenericFamily::Fantasy:
        return platform::FontRole::Fantasy;
    case GenericFamily::Emoji:
        return platform::FontRole::Emoji;
    case GenericFamily::Math:
        return platform::FontRole::Math;
    case GenericFamily::SystemUI:
        break;
    }
    return platform::FontRole::Ui;
}

const char* categoryName(GenericFamily kind) noexcept {
    switch (kind) {
    case GenericFamily::SansSerif:
        return "sans-serif";
    case GenericFamily::Serif:
        return "serif";
    case GenericFamily::Monospace:
        return "monospace";
    case GenericFamily::Cursive:
        return "cursive";
    case GenericFamily::Fantasy:
        return "fantasy";
    case GenericFamily::Emoji:
        return "emoji";
    case GenericFamily::Math:
        return "math";
    case GenericFamily::SystemUI:
        break;
    }
    return "system-ui";
}

// 字族内的偏好顺序：先样式，再字重，最后字宽；常规请求优先直立字面。
int stylePenalty(const FaceStyleInfo& style, FontStyle requested) noexcept {
    switch (requested) {
    case FontStyle::Italic:
        return style.italic ? 0 : (style.oblique ? 1 : 2);
    case FontStyle::Oblique:
        return style.oblique ? 0 : (style.italic ? 1 : 2);
    case FontStyle::Normal:
        break;
    }
    return style.italic || style.oblique ? 2 : 0;
}

int distance(std::uint16_t lhs, std::uint16_t rhs) noexcept {
    return lhs > rhs ? static_cast<int>(lhs - rhs) : static_cast<int>(rhs - lhs);
}

bool betterMatch(const FaceStyleInfo& candidate,
                 const FaceStyleInfo& best,
                 const Font& font,
                 bool hasBest) noexcept {
    if (!hasBest) {
        return true;
    }
    const std::array<int, 3> candidateKey{
        stylePenalty(candidate, font.style()),
        distance(candidate.weight, toOpenTypeWeight(font.weight())),
        distance(candidate.width, toOpenTypeWidth(font.stretch()))};
    const std::array<int, 3> bestKey{stylePenalty(best, font.style()),
                                     distance(best.weight, toOpenTypeWeight(font.weight())),
                                     distance(best.width, toOpenTypeWidth(font.stretch()))};
    return candidateKey < bestKey;
}

FontFamilyList roleList(platform::FontRole role, std::size_t limit) {
    FontFamilyList list;
    for (const std::string& name : platform::systemFontCandidates(role)) {
        if (list.size() >= limit) {
            break;
        }
        Result<FontFamily> family = FontFamily::fromName(name);
        if (family) {
            list.add(std::move(family).value());
        }
    }
    return list;
}

} // namespace

std::string fileBlobKey(std::string_view path) {
    return "file:" + std::string(path);
}

std::string memoryBlobKey(std::size_t size, std::uint64_t hash) {
    char buffer[24] = {};
    std::snprintf(buffer, sizeof(buffer), "%016llx", static_cast<unsigned long long>(hash));
    return "mem:" + std::to_string(size) + ":" + buffer;
}

std::uint64_t hashBytes(std::span<const std::byte> bytes) noexcept {
    std::uint64_t hash = 0xCBF29CE484222325ULL;
    for (const std::byte value : bytes) {
        hash ^= static_cast<std::uint64_t>(value);
        hash *= 0x100000001B3ULL;
    }
    return hash;
}

TextEngine& TextEngine::instance() {
    static TextEngine engine;
    return engine;
}

TextEngine::TextEngine() = default;
TextEngine::~TextEngine() = default;

Result<std::shared_ptr<const std::vector<std::byte>>>
TextEngine::blobForFile(const std::string& key, const std::string& path) {
    {
        const std::lock_guard lock(mutex_);
        if (const auto known = blobs_.find(key); known != blobs_.end()) {
            return known->second;
        }
    }

    Result<std::vector<std::byte>> bytes = platform::readFontFile(path);
    if (!bytes) {
        return bytes.error();
    }
    auto blob = std::make_shared<const std::vector<std::byte>>(std::move(bytes).value());

    const std::lock_guard lock(mutex_);
    return blobs_.emplace(key, std::move(blob)).first->second;
}

Result<std::shared_ptr<FontFace>>
TextEngine::faceForKey(const std::string& key,
                       std::shared_ptr<const std::vector<std::byte>> blob,
                       std::uint32_t faceIndex,
                       std::string_view name) {
    {
        const std::lock_guard lock(mutex_);
        if (const auto known = faces_.find(key); known != faces_.end()) {
            return known->second;
        }
    }

    Result<std::shared_ptr<FontFace>> opened = FontFace::open(std::move(blob), faceIndex, name);
    if (!opened) {
        return opened.error();
    }

    // Two threads can open the same face at once; the first one wins so every
    // caller shares a single FT_Face.
    const std::lock_guard lock(mutex_);
    return faces_.emplace(key, std::move(opened).value()).first->second;
}

Result<std::shared_ptr<FontFace>> TextEngine::faceFor(const FamilyFace& descriptor) {
    const std::string key = descriptor.blobKey + "#" + std::to_string(descriptor.faceIndex);
    {
        const std::lock_guard lock(mutex_);
        if (const auto known = faces_.find(key); known != faces_.end()) {
            return known->second;
        }
    }

    std::shared_ptr<const std::vector<std::byte>> blob;
    {
        const std::lock_guard lock(mutex_);
        if (const auto known = blobs_.find(descriptor.blobKey); known != blobs_.end()) {
            blob = known->second;
        }
    }
    if (blob == nullptr) {
        if (descriptor.path.empty()) {
            return Error{ErrorCode::Internal,
                         "the font blob for \"" + descriptor.blobKey + "\" is gone"};
        }
        Result<std::shared_ptr<const std::vector<std::byte>>> loaded =
            blobForFile(descriptor.blobKey, descriptor.path);
        if (!loaded) {
            return loaded.error();
        }
        blob = std::move(loaded).value();
    }
    const std::string_view name = descriptor.path.empty() ? std::string_view(descriptor.blobKey)
                                                          : std::string_view(descriptor.path);
    return faceForKey(key, std::move(blob), descriptor.faceIndex, name);
}

std::vector<std::shared_ptr<FontFace>> TextEngine::facesOf(const FontFamily& family) {
    std::vector<std::shared_ptr<FontFace>> faces;
    if (!FontAccess::hasData(family)) {
        return faces;
    }
    const std::vector<FamilyFace> descriptors = FontAccess::get(family).faces;
    faces.reserve(descriptors.size());
    for (const FamilyFace& descriptor : descriptors) {
        Result<std::shared_ptr<FontFace>> face = faceFor(descriptor);
        if (face) {
            faces.push_back(std::move(face).value());
        }
    }
    return faces;
}

Result<FontFamily> TextEngine::familyFromName(std::string_view familyName) {
    Result<platform::SystemFamilyInfo> info = platform::findSystemFontFamily(familyName);
    if (!info) {
        return info.error();
    }
    const platform::SystemFamilyInfo& found = info.value();
    if (found.faces.empty()) {
        return Error{ErrorCode::NotFound, "\"" + found.name + "\" has no loadable face"};
    }

    auto data = std::make_shared<FamilyData>();
    data->source = FontFamily::Source::Name;
    data->name = found.name;
    data->key = "name:" + asciiLower(found.name);
    for (const platform::SystemFaceInfo& face : found.faces) {
        FamilyFace descriptor;
        descriptor.blobKey = fileBlobKey(face.file.path);
        descriptor.path = face.file.path;
        descriptor.faceIndex = face.file.faceIndex;
        data->faces.push_back(std::move(descriptor));
    }
    return FontAccess::adopt(std::move(data));
}

Result<FontFamily> TextEngine::familyFromFile(std::string_view path, std::uint32_t faceIndex) {
    if (path.empty()) {
        return Error{ErrorCode::InvalidArgument, "the font path is empty"};
    }
    const std::string ownedPath(path);
    const std::string blobKey = fileBlobKey(ownedPath);

    Result<std::shared_ptr<const std::vector<std::byte>>> blob = blobForFile(blobKey, ownedPath);
    if (!blob) {
        return blob.error();
    }
    Result<std::shared_ptr<FontFace>> face =
        faceForKey(blobKey + "#" + std::to_string(faceIndex), blob.value(), faceIndex, ownedPath);
    if (!face) {
        return face.error();
    }

    auto data = std::make_shared<FamilyData>();
    data->source = FontFamily::Source::File;
    data->filePath = ownedPath;
    data->faceIndex = faceIndex;
    data->name =
        face.value()->familyName().empty() ? fileStem(ownedPath) : face.value()->familyName();
    data->key = "file:" + ownedPath + "#" + std::to_string(faceIndex);
    FamilyFace descriptor;
    descriptor.blobKey = blobKey;
    descriptor.path = ownedPath;
    descriptor.faceIndex = faceIndex;
    data->faces.push_back(std::move(descriptor));
    return FontAccess::adopt(std::move(data));
}

Result<FontFamily> TextEngine::familyFromMemory(std::span<const std::byte> bytes,
                                                std::uint32_t faceIndex) {
    if (bytes.empty()) {
        return Error{ErrorCode::InvalidArgument, "the font data is empty"};
    }
    const std::uint64_t hash = hashBytes(bytes);
    auto blob = std::make_shared<const std::vector<std::byte>>(bytes.begin(), bytes.end());
    const std::string blobKey = memoryBlobKey(blob->size(), hash);
    {
        const std::lock_guard lock(mutex_);
        if (const auto known = blobs_.find(blobKey); known == blobs_.end()) {
            blobs_.emplace(blobKey, blob);
        }
    }

    Result<std::shared_ptr<FontFace>> face = faceForKey(
        blobKey + "#" + std::to_string(faceIndex), std::move(blob), faceIndex, "in-memory font");
    if (!face) {
        return face.error();
    }

    auto data = std::make_shared<FamilyData>();
    data->source = FontFamily::Source::Memory;
    data->name = face.value()->familyName();
    data->key = blobKey + "#" + std::to_string(faceIndex);
    data->blobHash = hash;
    data->blobSize = bytes.size();
    FamilyFace descriptor;
    descriptor.blobKey = blobKey;
    descriptor.faceIndex = faceIndex;
    data->faces.push_back(std::move(descriptor));
    return FontAccess::adopt(std::move(data));
}

FontFamily TextEngine::genericFamily(GenericFamily kind) {
    auto data = std::make_shared<FamilyData>();
    data->source = FontFamily::Source::Generic;
    data->genericKind = kind;
    data->key =
        "generic:" + std::to_string(static_cast<std::underlying_type_t<GenericFamily>>(kind));

    std::size_t families = 0;
    for (const std::string& name : platform::systemFontCandidates(roleOf(kind))) {
        if (families >= kMaxFamiliesPerRole) {
            break;
        }
        Result<platform::SystemFamilyInfo> info = platform::findSystemFontFamily(name);
        if (!info) {
            continue;
        }
        ++families;
        if (data->name.empty()) {
            data->name = info.value().name;
        }
        for (const platform::SystemFaceInfo& face : info.value().faces) {
            FamilyFace descriptor;
            descriptor.blobKey = fileBlobKey(face.file.path);
            descriptor.path = face.file.path;
            descriptor.faceIndex = face.file.faceIndex;
            data->faces.push_back(std::move(descriptor));
        }
    }
    if (data->name.empty()) {
        data->name = categoryName(kind);
    }
    return FontAccess::adopt(std::move(data));
}

FontFamilyList TextEngine::roleFamilies(platform::FontRole role) {
    const int key = static_cast<int>(role);
    {
        const std::lock_guard lock(roleMutex_);
        if (const auto known = roleCache_.find(key); known != roleCache_.end()) {
            return known->second;
        }
    }
    // 平台查询要为每个候选名建一次 DirectWrite 集合并读字体面，是 `Font::systemUI()`
    // 绝大多数开销的来源；候选表在进程内不变，因此只算一次。
    FontFamilyList computed = roleList(role, kMaxFamiliesPerRole);
    const std::lock_guard lock(roleMutex_);
    return roleCache_.emplace(key, std::move(computed)).first->second;
}

FontFamilyList TextEngine::systemUIFamilies() {
    FontFamilyList list = roleFamilies(platform::FontRole::Ui);
    // A UI chain needs emoji and symbols even when the primary face covers the
    // usual Latin text.
    list.append(roleFamilies(platform::FontRole::Emoji));
    list.append(roleFamilies(platform::FontRole::Cjk));
    if (list.empty()) {
        log(LogLevel::Warning, "no system UI font was found; text will draw .notdef");
    }
    return list;
}

FontFamilyList TextEngine::builtinFallback(const std::string& scriptTag) {
    if (scriptTag == "zsye") {
        return roleFamilies(platform::FontRole::Emoji);
    }
    if (scriptTag == "hani" || scriptTag == "hira" || scriptTag == "kana" || scriptTag == "hang" ||
        scriptTag == "bopo") {
        return roleFamilies(platform::FontRole::Cjk);
    }
    if (scriptTag == "arab" || scriptTag == "syrc" || scriptTag == "thaa") {
        return roleFamilies(platform::FontRole::Arabic);
    }
    return systemUIFamilies();
}

FontFamilyList TextEngine::defaultFallback(std::string_view scriptTag) {
    const std::string key = asciiLower(scriptTag);
    {
        const std::lock_guard lock(mutex_);
        if (const auto known = scriptChains_.find(key); known != scriptChains_.end()) {
            return known->second;
        }
    }
    // Built in chains come from the platform, so they are computed outside the
    // lock and then cached like an explicit override.
    FontFamilyList computed = builtinFallback(key);
    const std::lock_guard lock(mutex_);
    return scriptChains_.emplace(key, std::move(computed)).first->second;
}

void TextEngine::setFallbackChain(std::string_view scriptTag, FontFamilyList families) {
    const std::lock_guard lock(mutex_);
    scriptChains_.insert_or_assign(asciiLower(scriptTag), std::move(families));
}

FontFamilyList TextEngine::globalFallback() {
    {
        const std::lock_guard lock(mutex_);
        if (!globalFallback_.empty()) {
            return globalFallback_;
        }
    }
    FontFamilyList computed = systemUIFamilies();
    const std::lock_guard lock(mutex_);
    if (globalFallback_.empty()) {
        globalFallback_ = std::move(computed);
    }
    return globalFallback_;
}

void TextEngine::setGlobalFallback(FontFamilyList families) {
    const std::lock_guard lock(mutex_);
    globalFallback_ = std::move(families);
}

FontFallbackPolicy TextEngine::policy() {
    const std::lock_guard lock(mutex_);
    return policy_;
}

void TextEngine::setPolicy(FontFallbackPolicy policy) {
    const std::lock_guard lock(mutex_);
    policy_ = std::move(policy);
}

ItemizeOptions TextEngine::itemizeOptions() {
    ItemizeOptions options;
    options.policy = policy();
    options.globalFallback = globalFallback();
    options.scriptFallback = [](std::string_view script) {
        return TextEngine::instance().defaultFallback(script);
    };
    return options;
}

std::vector<std::string> TextEngine::installedFamilies() {
    return platform::systemFontFamilyNames();
}

void TextEngine::clearCache() {
    {
        const std::lock_guard lock(mutex_);
        blobs_.clear();
        faces_.clear();
        coverage_.clear();
        families_.clear();
    }
    const std::lock_guard roleLock(roleMutex_);
    roleCache_.clear();
}

bool TextEngine::covers(const FontFamily& family, char32_t codepoint) {
    if (!FontAccess::hasData(family)) {
        return false;
    }
    // 每个码位都重新枚举字族的字体面太贵：整形一段 n 字符的文本会问 n 次，
    // 打字时每敲一下就把整段重问一遍。按（字族, 码位）记住答案，命中时只是一次
    // 哈希查找。字族句柄由缓存持有，载荷因此始终有效。
    const void* identity = &FontAccess::get(family);
    {
        const std::lock_guard lock(mutex_);
        const auto familyEntry = coverage_.find(identity);
        if (familyEntry != coverage_.end()) {
            const auto known = familyEntry->second.find(codepoint);
            if (known != familyEntry->second.end()) {
                return known->second;
            }
        }
    }
    bool covered = false;
    for (const std::shared_ptr<FontFace>& face : facesOf(family)) {
        if (face->covers(codepoint)) {
            covered = true;
            break;
        }
    }
    {
        const std::lock_guard lock(mutex_);
        auto& entry = coverage_[identity];
        if (entry.empty()) {
            // 载荷指针只有在字族活着时才有效，这里顺手把句柄存进同一个表。
            families_.emplace(identity, family);
        }
        entry.emplace(codepoint, covered);
    }
    return covered;
}

bool TextEngine::providesColorEmoji(const FontFamily& family, const Font& font) {
    const ResolvedFace match = matchFace(family, font);
    return match.face != nullptr && match.face->hasColor();
}

ResolvedFace TextEngine::matchFace(const FontFamily& family, const Font& font) {
    ResolvedFace resolved;
    resolved.family = family;

    const std::vector<std::shared_ptr<FontFace>> faces = facesOf(family);
    if (faces.empty()) {
        return resolved;
    }
    for (const std::shared_ptr<FontFace>& face : faces) {
        if (betterMatch(face->style(), resolved.style, font, resolved.face != nullptr)) {
            resolved.face = face;
            resolved.style = face->style();
        }
    }

    const Synthesis synthesis = decideSynthesis(resolved.style, font, policy());
    resolved.syntheticBold = synthesis.bold;
    resolved.syntheticOblique = synthesis.oblique;
    return resolved;
}

std::shared_ptr<FontFace> openFace(const FontFamily& family, const Font& font) {
    return TextEngine::instance().matchFace(family, font).face;
}

std::uint32_t glyphIndexFor(const std::shared_ptr<FontFace>& face, char32_t codepoint) {
    return face == nullptr ? 0 : face->glyphIndex(codepoint);
}

} // namespace jewel::detail
