// Public font value types plus the FontManager facade. The heavy lifting lives in
// font_manager.cpp (caches, platform font database) and font_face.cpp (FreeType).

#include <jewel/core/log.hpp>
#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <utility>

#include "text/fallback.hpp"
#include "text/font_data.hpp"
#include "text/font_manager.hpp"
#include "text/font_types.hpp"

namespace jewel {

namespace {

void appendFloat(std::string& target, float value) {
    char buffer[32] = {};
    const std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer) - 1, value);
    if (result.ec == std::errc{}) {
        target.append(buffer, result.ptr);
    } else {
        target.append("0");
    }
}

void appendUnsigned(std::string& target, std::uint32_t value, int base = 10) {
    char buffer[16] = {};
    const std::to_chars_result result =
        std::to_chars(buffer, buffer + sizeof(buffer) - 1, value, base);
    if (result.ec == std::errc{}) {
        target.append(buffer, result.ptr);
    } else {
        target.append("0");
    }
}

std::size_t hashString(std::string_view text) noexcept {
    std::size_t hash = static_cast<std::size_t>(0xCBF29CE484222325ULL);
    for (const char character : text) {
        hash ^= static_cast<unsigned char>(character);
        hash *= static_cast<std::size_t>(0x100000001B3ULL);
    }
    return hash;
}

std::string buildFontKey(const detail::FontData& data) {
    std::string key;
    for (const FontFamily& family : data.families.families()) {
        key.append(family.key());
        key.push_back(',');
    }
    key.append("|s=");
    appendFloat(key, data.size);
    key.append("|w=");
    appendUnsigned(key, static_cast<std::uint32_t>(data.weight));
    key.append("|i=");
    appendUnsigned(key, static_cast<std::uint32_t>(data.style));
    key.append("|t=");
    appendUnsigned(key, static_cast<std::uint32_t>(data.stretch));
    key.append("|o=");
    appendFloat(key, data.opticalSize);
    key.append(data.syntheticBold ? "|sb" : "|nb");
    key.append(data.syntheticOblique ? "|so" : "|no");
    for (const FontFeature& feature : data.features) {
        key.append("|f=");
        appendUnsigned(key, feature.tag, 16);
        key.push_back(':');
        appendUnsigned(key, feature.value);
    }
    for (const FontVariation& variation : data.variations) {
        key.append("|v=");
        appendUnsigned(key, variation.tag, 16);
        key.push_back(':');
        appendFloat(key, variation.value);
    }
    return key;
}

/// Copies the payload, applies `mutate`, and refreshes the cache identity.
template <class Mutator>
Font derive(const Font& font, Mutator mutate) {
    auto data = std::make_shared<detail::FontData>(detail::FontAccess::get(font));
    mutate(*data);
    data->key = buildFontKey(*data);
    return detail::FontAccess::adopt(std::move(data));
}

} // namespace

std::uint16_t toOpenTypeWeight(FontWeight weight) noexcept {
    const auto value = static_cast<std::uint16_t>(weight);
    return std::clamp<std::uint16_t>(value, 100, 900);
}

std::uint16_t toOpenTypeWidth(FontStretch stretch) noexcept {
    const auto value = static_cast<std::uint16_t>(stretch);
    return std::clamp<std::uint16_t>(value, 1, 9);
}

FontWeight fontWeightFromOpenType(std::uint16_t usWeightClass) noexcept {
    const std::uint16_t clamped = std::clamp<std::uint16_t>(usWeightClass, 100, 900);
    // Snap to the nearest hundred, which is what every UI weight name maps to.
    const std::uint16_t snapped = static_cast<std::uint16_t>((clamped + 50) / 100 * 100);
    return static_cast<FontWeight>(std::clamp<std::uint16_t>(snapped, 100, 900));
}

FontStretch fontStretchFromOpenType(std::uint16_t usWidthClass) noexcept {
    return static_cast<FontStretch>(std::clamp<std::uint16_t>(usWidthClass, 1, 9));
}

// ---------------------------------------------------------------------------
// FontFamily

Result<FontFamily> FontFamily::fromName(std::string_view familyName) {
    if (familyName.empty()) {
        return Error{ErrorCode::InvalidArgument, "the font family name is empty"};
    }
    return detail::TextEngine::instance().familyFromName(familyName);
}

Result<FontFamily> FontFamily::fromFile(std::string_view path, std::uint32_t faceIndex) {
    return detail::TextEngine::instance().familyFromFile(path, faceIndex);
}

FontFamily FontFamily::generic(GenericFamily kind) {
    return detail::TextEngine::instance().genericFamily(kind);
}

FontFamily FontFamily::systemUI() {
    const FontFamilyList families = detail::TextEngine::instance().systemUIFamilies();
    if (!families.empty()) {
        return families.primary();
    }
    return generic(GenericFamily::SystemUI);
}

FontFamily::Source FontFamily::source() const noexcept {
    return data_ != nullptr ? data_->source : Source::Invalid;
}

std::string_view FontFamily::name() const noexcept {
    return data_ != nullptr ? std::string_view(data_->name) : std::string_view{};
}

GenericFamily FontFamily::genericKind() const noexcept {
    return data_ != nullptr ? data_->genericKind : GenericFamily::SystemUI;
}

std::string_view FontFamily::filePath() const noexcept {
    return data_ != nullptr ? std::string_view(data_->filePath) : std::string_view{};
}

std::uint32_t FontFamily::faceIndex() const noexcept {
    return data_ != nullptr ? data_->faceIndex : 0;
}

std::string_view FontFamily::key() const noexcept {
    return data_ != nullptr ? std::string_view(data_->key) : std::string_view{};
}

std::size_t FontFamily::hash() const noexcept {
    return hashString(key());
}

// ---------------------------------------------------------------------------
// FontFamilyList

FontFamilyList::FontFamilyList(std::initializer_list<FontFamily> families) {
    families_.reserve(families.size());
    for (const FontFamily& family : families) {
        add(family);
    }
}

FontFamilyList& FontFamilyList::add(FontFamily family) {
    if (family.isValid()) {
        families_.push_back(std::move(family));
    }
    return *this;
}

FontFamilyList& FontFamilyList::append(const FontFamilyList& other) {
    families_.reserve(families_.size() + other.families_.size());
    for (const FontFamily& family : other.families_) {
        families_.push_back(family);
    }
    return *this;
}

bool FontFamilyList::empty() const noexcept {
    return families_.empty();
}

std::size_t FontFamilyList::size() const noexcept {
    return families_.size();
}

FontFamily FontFamilyList::primary() const noexcept {
    return families_.empty() ? FontFamily{} : families_.front();
}

const FontFamily& FontFamilyList::at(std::size_t index) const {
    return families_.at(index);
}

std::span<const FontFamily> FontFamilyList::families() const noexcept {
    return families_;
}

Result<FontFamilyList>
FontFamilyList::fromNames(std::initializer_list<std::string_view> familyNames) {
    FontFamilyList families;
    for (const std::string_view name : familyNames) {
        Result<FontFamily> family = FontFamily::fromName(name);
        if (!family) {
            log(LogLevel::Warning,
                "font family \"" + std::string(name) + "\" is not installed and is skipped");
            continue;
        }
        families.add(std::move(family).value());
    }
    if (families.empty()) {
        return Error{ErrorCode::NotFound, "none of the requested font families is installed"};
    }
    return families;
}

std::size_t FontFamilyList::hash() const noexcept {
    std::size_t hash = 0;
    for (const FontFamily& family : families_) {
        hash = detail::hashCombine(hash, family.hash());
    }
    return hash;
}

// ---------------------------------------------------------------------------
// Font

Font Font::systemDefault(float size) {
    return fromFamilies(detail::TextEngine::instance().systemUIFamilies(), size);
}

Font Font::systemUI(float size) {
    return fromFamily(FontFamily::systemUI(), size);
}

Font Font::fromFamily(FontFamily family, float size) {
    FontFamilyList families;
    families.add(std::move(family));
    return fromFamilies(std::move(families), size);
}

Font Font::fromFamilies(FontFamilyList families, float size) {
    if (families.empty() || !(size > 0.0f)) {
        return Font{};
    }
    auto data = std::make_shared<detail::FontData>();
    data->families = std::move(families);
    data->size = size;
    data->key = buildFontKey(*data);
    return detail::FontAccess::adopt(std::move(data));
}

Font Font::withFamilies(FontFamilyList families) const {
    if (!isValid() || families.empty()) {
        return Font{};
    }
    return derive(*this,
                  [&families](detail::FontData& data) { data.families = std::move(families); });
}

Font Font::withPrimaryFamily(FontFamily family) const {
    if (!isValid() || !family.isValid()) {
        return *this;
    }
    FontFamilyList families;
    families.add(std::move(family));
    // Everything except the previous primary stays in the chain.
    const std::span<const FontFamily> existing = data_->families.families();
    for (std::size_t i = 1; i < existing.size(); ++i) {
        families.add(existing[i]);
    }
    return derive(*this,
                  [&families](detail::FontData& data) { data.families = std::move(families); });
}

Font Font::withFallback(FontFamily family) const {
    if (!isValid()) {
        return Font{};
    }
    return derive(*this, [&family](detail::FontData& data) { data.families.add(family); });
}

Font Font::withFallbacks(FontFamilyList families) const {
    if (!isValid()) {
        return Font{};
    }
    return derive(*this, [&families](detail::FontData& data) {
        FontFamilyList merged;
        merged.add(data.families.primary());
        merged.append(families);
        data.families = std::move(merged);
    });
}

Font Font::withSize(float size) const {
    if (!isValid() || !(size > 0.0f)) {
        return Font{};
    }
    return derive(*this, [size](detail::FontData& data) { data.size = size; });
}

Font Font::withWeight(FontWeight weight) const {
    if (!isValid()) {
        return Font{};
    }
    return derive(*this, [weight](detail::FontData& data) { data.weight = weight; });
}

Font Font::withStyle(FontStyle style) const {
    if (!isValid()) {
        return Font{};
    }
    return derive(*this, [style](detail::FontData& data) { data.style = style; });
}

Font Font::withStretch(FontStretch stretch) const {
    if (!isValid()) {
        return Font{};
    }
    return derive(*this, [stretch](detail::FontData& data) { data.stretch = stretch; });
}

Font Font::withFeatures(std::span<const FontFeature> features) const {
    if (!isValid()) {
        return Font{};
    }
    return derive(*this, [features](detail::FontData& data) {
        data.features.assign(features.begin(), features.end());
    });
}

Font Font::withVariations(std::span<const FontVariation> variations) const {
    if (!isValid()) {
        return Font{};
    }
    return derive(*this, [variations](detail::FontData& data) {
        data.variations.assign(variations.begin(), variations.end());
    });
}

Font Font::withOpticalSize(float value) const {
    if (!isValid()) {
        return Font{};
    }
    return derive(*this, [value](detail::FontData& data) { data.opticalSize = value; });
}

Font Font::withSyntheticBold(bool enabled) const {
    if (!isValid()) {
        return Font{};
    }
    return derive(*this, [enabled](detail::FontData& data) { data.syntheticBold = enabled; });
}

Font Font::withSyntheticOblique(bool enabled) const {
    if (!isValid()) {
        return Font{};
    }
    return derive(*this, [enabled](detail::FontData& data) { data.syntheticOblique = enabled; });
}

bool Font::isValid() const noexcept {
    return data_ != nullptr && data_->size > 0.0f && !data_->families.empty();
}

FontFamilyList Font::families() const {
    return data_ != nullptr ? data_->families : FontFamilyList{};
}

FontFamily Font::primaryFamily() const {
    return data_ != nullptr ? data_->families.primary() : FontFamily{};
}

float Font::size() const noexcept {
    return data_ != nullptr ? data_->size : 0.0f;
}

FontWeight Font::weight() const noexcept {
    return data_ != nullptr ? data_->weight : FontWeight::Regular;
}

FontStyle Font::style() const noexcept {
    return data_ != nullptr ? data_->style : FontStyle::Normal;
}

FontStretch Font::stretch() const noexcept {
    return data_ != nullptr ? data_->stretch : FontStretch::Normal;
}

std::span<const FontFeature> Font::features() const {
    return data_ != nullptr ? std::span<const FontFeature>(data_->features)
                            : std::span<const FontFeature>{};
}

std::span<const FontVariation> Font::variations() const {
    return data_ != nullptr ? std::span<const FontVariation>(data_->variations)
                            : std::span<const FontVariation>{};
}

float Font::opticalSize() const noexcept {
    return data_ != nullptr ? data_->opticalSize : 0.0f;
}

bool Font::syntheticBold() const noexcept {
    return data_ != nullptr && data_->syntheticBold;
}

bool Font::syntheticOblique() const noexcept {
    return data_ != nullptr && data_->syntheticOblique;
}

std::string_view Font::key() const noexcept {
    return data_ != nullptr ? std::string_view(data_->key) : std::string_view{};
}

std::size_t Font::hash() const noexcept {
    return hashString(key());
}

// ---------------------------------------------------------------------------
// FontManager

FontManager& FontManager::instance() {
    static FontManager manager;
    return manager;
}

FontManager::FontManager() = default;
FontManager::~FontManager() = default;

Result<FontFamily> FontManager::loadFromFile(std::string_view path, std::uint32_t faceIndex) {
    return detail::TextEngine::instance().familyFromFile(path, faceIndex);
}

Result<FontFamily> FontManager::loadFromMemory(std::span<const std::byte> data,
                                               std::uint32_t faceIndex) {
    return detail::TextEngine::instance().familyFromMemory(data, faceIndex);
}

Result<FontFamily> FontManager::findFamily(std::string_view familyName) {
    return FontFamily::fromName(familyName);
}

FontFamilyList FontManager::systemUIFamilies() {
    return detail::TextEngine::instance().systemUIFamilies();
}

FontFamilyList FontManager::defaultFallback(std::string_view scriptTag) {
    if (scriptTag.empty()) {
        return detail::TextEngine::instance().globalFallback();
    }
    return detail::TextEngine::instance().defaultFallback(scriptTag);
}

void FontManager::setFallbackChain(std::string_view scriptTag, FontFamilyList families) {
    detail::TextEngine::instance().setFallbackChain(scriptTag, std::move(families));
}

void FontManager::setGlobalFallback(FontFamilyList families) {
    detail::TextEngine::instance().setGlobalFallback(std::move(families));
}

FontFallbackPolicy FontManager::fallbackPolicy() const {
    return detail::TextEngine::instance().policy();
}

void FontManager::setFallbackPolicy(FontFallbackPolicy policy) {
    detail::TextEngine::instance().setPolicy(std::move(policy));
}

std::vector<FontManager::MissingGlyph> FontManager::missingGlyphs(const Font& font,
                                                                  std::string_view utf8) const {
    std::vector<MissingGlyph> missing;
    if (!font.isValid() || utf8.empty()) {
        return missing;
    }

    detail::TextEngine& engine = detail::TextEngine::instance();
    detail::ItemizeOptions options;
    options.policy = engine.policy();
    options.globalFallback = engine.globalFallback();
    options.scriptFallback = [](std::string_view script) {
        return detail::TextEngine::instance().defaultFallback(script);
    };
    const detail::ItemizeResult result = detail::itemizeText(utf8, font, engine, options);
    missing.reserve(result.missing.size());
    for (const detail::MissingCodepoint& entry : result.missing) {
        missing.push_back(MissingGlyph{entry.codepoint, entry.script});
    }
    return missing;
}

std::vector<std::string> FontManager::installedFamilies() const {
    return detail::TextEngine::instance().installedFamilies();
}

void FontManager::clearCache() {
    detail::TextEngine::instance().clearCache();
}

} // namespace jewel
