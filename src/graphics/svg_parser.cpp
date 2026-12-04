#include <jewel/graphics/svg_document.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/path_shape.hpp>

#include "graphics/svg_internal.hpp"

namespace jewel {

namespace {

// 与设计 02 §4.4 一致的安全上限。
constexpr std::size_t kMaxDepth = 64;
constexpr std::size_t kMaxElements = 100000;

constexpr float kPi = 3.14159265358979323846f;

// ---------------------------------------------------------------------------
// 文本处理
// ---------------------------------------------------------------------------

bool isSpace(char value) noexcept {
    return value == ' ' || value == '\t' || value == '\n' || value == '\r' || value == '\f';
}

char toLower(char value) noexcept {
    return value >= 'A' && value <= 'Z' ? static_cast<char>(value - 'A' + 'a') : value;
}

bool equalsIgnoreCase(std::string_view left, std::string_view right) noexcept {
    if (left.size() != right.size()) {
        return false;
    }
    for (std::size_t index = 0; index < left.size(); ++index) {
        if (toLower(left[index]) != toLower(right[index])) {
            return false;
        }
    }
    return true;
}

std::string lowerCase(std::string_view text) {
    std::string result;
    result.reserve(text.size());
    for (const char value : text) {
        result.push_back(toLower(value));
    }
    return result;
}

std::string_view trimSpace(std::string_view text) noexcept {
    while (!text.empty() && isSpace(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && isSpace(text.back())) {
        text.remove_suffix(1);
    }
    return text;
}

// 去掉命名空间前缀并小写化，例如 `svg:rect` 取 `rect`。
std::string localName(std::string_view name) {
    const std::size_t colon = name.rfind(':');
    const std::string_view local = colon == std::string_view::npos ? name : name.substr(colon + 1);
    return lowerCase(local);
}

void appendUtf8(std::string& out, unsigned code) {
    if (code < 0x80u) {
        out.push_back(static_cast<char>(code));
    } else if (code < 0x800u) {
        out.push_back(static_cast<char>(0xC0u | (code >> 6)));
        out.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
    } else if (code < 0x10000u) {
        out.push_back(static_cast<char>(0xE0u | (code >> 12)));
        out.push_back(static_cast<char>(0x80u | ((code >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (code >> 18)));
        out.push_back(static_cast<char>(0x80u | ((code >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((code >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
    }
}

// 只展开预定义实体与数字字符引用：自定义实体依赖 DTD，而 DTD 被禁用。
bool decodeEntities(std::string_view text, std::string& out) {
    out.clear();
    out.reserve(text.size());
    for (std::size_t index = 0; index < text.size(); ++index) {
        const char value = text[index];
        if (value != '&') {
            out.push_back(value);
            continue;
        }
        const std::size_t end = text.find(';', index + 1);
        if (end == std::string_view::npos || end - index > 12) {
            return false;
        }
        const std::string_view name = text.substr(index + 1, end - index - 1);
        if (name == "amp") {
            out.push_back('&');
        } else if (name == "lt") {
            out.push_back('<');
        } else if (name == "gt") {
            out.push_back('>');
        } else if (name == "quot") {
            out.push_back('"');
        } else if (name == "apos") {
            out.push_back('\'');
        } else if (!name.empty() && name.front() == '#') {
            const bool hex = name.size() > 1 && (name[1] == 'x' || name[1] == 'X');
            const std::string_view digits = hex ? name.substr(2) : name.substr(1);
            if (digits.empty()) {
                return false;
            }
            unsigned code = 0;
            for (const char digit : digits) {
                unsigned digitValue = 0;
                if (digit >= '0' && digit <= '9') {
                    digitValue = static_cast<unsigned>(digit - '0');
                } else if (hex && digit >= 'a' && digit <= 'f') {
                    digitValue = static_cast<unsigned>(digit - 'a' + 10);
                } else if (hex && digit >= 'A' && digit <= 'F') {
                    digitValue = static_cast<unsigned>(digit - 'A' + 10);
                } else {
                    return false;
                }
                code = code * (hex ? 16u : 10u) + digitValue;
                if (code > 0x10FFFFu) {
                    return false;
                }
            }
            appendUtf8(out, code);
        } else {
            return false;
        }
        index = end;
    }
    return true;
}

// ---------------------------------------------------------------------------
// 数值扫描
// ---------------------------------------------------------------------------

// 在文本上顺序读取数字，跳过逗号与空白分隔符。
struct NumberScanner {
    std::string_view text;
    std::size_t index = 0;

    bool atEnd() const noexcept { return index >= text.size(); }

    void skipSeparators() noexcept {
        while (index < text.size() && (isSpace(text[index]) || text[index] == ',')) {
            ++index;
        }
    }

    bool number(float& out) noexcept {
        skipSeparators();
        if (index >= text.size()) {
            return false;
        }
        const std::size_t start = index;
        if (text[index] == '+' || text[index] == '-') {
            ++index;
        }
        bool digits = false;
        while (index < text.size() && text[index] >= '0' && text[index] <= '9') {
            ++index;
            digits = true;
        }
        if (index < text.size() && text[index] == '.') {
            ++index;
            while (index < text.size() && text[index] >= '0' && text[index] <= '9') {
                ++index;
                digits = true;
            }
        }
        if (!digits) {
            index = start;
            return false;
        }
        if (index < text.size() && (text[index] == 'e' || text[index] == 'E')) {
            const std::size_t beforeExponent = index;
            ++index;
            if (index < text.size() && (text[index] == '+' || text[index] == '-')) {
                ++index;
            }
            bool exponentDigits = false;
            while (index < text.size() && text[index] >= '0' && text[index] <= '9') {
                ++index;
                exponentDigits = true;
            }
            if (!exponentDigits) {
                index = beforeExponent;
            }
        }
        const std::string_view slice = text.substr(start, index - start);
        float value = 0.0f;
        const auto parsed = std::from_chars(slice.data(), slice.data() + slice.size(), value);
        if (parsed.ec != std::errc{} || parsed.ptr != slice.data() + slice.size() ||
            !std::isfinite(value)) {
            index = start;
            return false;
        }
        out = value;
        return true;
    }
};

// 解析带单位的长度；`%` 相对 `reference` 换算。
bool parseLength(std::string_view text, float reference, float& out) noexcept {
    NumberScanner scanner{text, 0};
    float value = 0.0f;
    if (!scanner.number(value)) {
        return false;
    }
    std::string_view unit = text.substr(scanner.index);
    while (!unit.empty() && isSpace(unit.front())) {
        unit.remove_prefix(1);
    }
    while (!unit.empty() && isSpace(unit.back())) {
        unit.remove_suffix(1);
    }
    float scale = 1.0f;
    if (unit.empty() || equalsIgnoreCase(unit, "px")) {
        scale = 1.0f;
    } else if (equalsIgnoreCase(unit, "pt")) {
        scale = 96.0f / 72.0f;
    } else if (equalsIgnoreCase(unit, "pc")) {
        scale = 16.0f;
    } else if (equalsIgnoreCase(unit, "mm")) {
        scale = 96.0f / 25.4f;
    } else if (equalsIgnoreCase(unit, "cm")) {
        scale = 96.0f / 2.54f;
    } else if (equalsIgnoreCase(unit, "in")) {
        scale = 96.0f;
    } else if (equalsIgnoreCase(unit, "em")) {
        scale = 16.0f;
    } else if (equalsIgnoreCase(unit, "ex")) {
        scale = 8.0f;
    } else if (unit == "%") {
        scale = reference / 100.0f;
    } else {
        return false;
    }
    const float result = value * scale;
    if (!std::isfinite(result)) {
        return false;
    }
    out = result;
    return true;
}

// ---------------------------------------------------------------------------
// 颜色
// ---------------------------------------------------------------------------

int hexDigit(char value) noexcept {
    if (value >= '0' && value <= '9') {
        return value - '0';
    }
    if (value >= 'a' && value <= 'f') {
        return value - 'a' + 10;
    }
    if (value >= 'A' && value <= 'F') {
        return value - 'A' + 10;
    }
    return -1;
}

bool parseHexColor(std::string_view digits, Color& out) noexcept {
    for (const char value : digits) {
        if (hexDigit(value) < 0) {
            return false;
        }
    }
    const auto channel = [](int value) { return static_cast<float>(value) / 255.0f; };
    const auto pair = [](char high, char low) {
        return hexDigit(high) * 16 + hexDigit(low);
    };
    if (digits.size() == 3 || digits.size() == 4) {
        const int r = hexDigit(digits[0]) * 17;
        const int g = hexDigit(digits[1]) * 17;
        const int b = hexDigit(digits[2]) * 17;
        const int a = digits.size() == 4 ? hexDigit(digits[3]) * 17 : 255;
        out = Color::fromSrgb(channel(r), channel(g), channel(b), channel(a));
        return true;
    }
    if (digits.size() == 6 || digits.size() == 8) {
        const int r = pair(digits[0], digits[1]);
        const int g = pair(digits[2], digits[3]);
        const int b = pair(digits[4], digits[5]);
        const int a = digits.size() == 8 ? pair(digits[6], digits[7]) : 255;
        out = Color::fromSrgb(channel(r), channel(g), channel(b), channel(a));
        return true;
    }
    return false;
}

struct NamedColor {
    std::string_view name;
    std::uint32_t argb;
};

// 常用命名色；未列出的名字视为无效。
constexpr std::array<NamedColor, 30> kNamedColors{{
    {"black", 0xFF000000u},   {"silver", 0xFFC0C0C0u}, {"gray", 0xFF808080u},
    {"grey", 0xFF808080u},    {"white", 0xFFFFFFFFu},  {"maroon", 0xFF800000u},
    {"red", 0xFFFF0000u},     {"purple", 0xFF800080u}, {"fuchsia", 0xFFFF00FFu},
    {"magenta", 0xFFFF00FFu}, {"green", 0xFF008000u},  {"lime", 0xFF00FF00u},
    {"olive", 0xFF808000u},   {"yellow", 0xFFFFFF00u}, {"navy", 0xFF000080u},
    {"blue", 0xFF0000FFu},    {"teal", 0xFF008080u},   {"aqua", 0xFF00FFFFu},
    {"cyan", 0xFF00FFFFu},    {"orange", 0xFFFFA500u}, {"pink", 0xFFFFC0CBu},
    {"brown", 0xFFA52A2Au},   {"gold", 0xFFFFD700u},   {"indigo", 0xFF4B0082u},
    {"violet", 0xFFEE82EEu},  {"beige", 0xFFF5F5DCu},  {"ivory", 0xFFFFFFF0u},
    {"khaki", 0xFFF0E68Cu},   {"salmon", 0xFFFA8072u}, {"tomato", 0xFFFF6347u},
}};

// `rgb(r, g, b)`、`rgb(r%, g%, b%)` 与 `rgba(..., a)`。
bool parseRgbFunction(std::string_view body, Color& out) noexcept {
    NumberScanner scanner{body, 0};
    std::array<float, 4> values{0.0f, 0.0f, 0.0f, 1.0f};
    std::array<bool, 4> percent{false, false, false, false};
    std::size_t count = 0;
    while (count < values.size()) {
        scanner.skipSeparators();
        float value = 0.0f;
        if (!scanner.number(value)) {
            break;
        }
        bool isPercent = false;
        if (scanner.index < body.size() && body[scanner.index] == '%') {
            isPercent = true;
            ++scanner.index;
        }
        values[count] = value;
        percent[count] = isPercent;
        ++count;
    }
    scanner.skipSeparators();
    if (count < 3 || !scanner.atEnd()) {
        return false;
    }
    const auto channel = [](float value, bool isPercent) {
        return std::clamp(isPercent ? value / 100.0f : value / 255.0f, 0.0f, 1.0f);
    };
    const float alpha = count == 4 ? channel(values[3], percent[3]) : 1.0f;
    out = Color::fromSrgb(channel(values[0], percent[0]), channel(values[1], percent[1]),
                          channel(values[2], percent[2]), alpha);
    return true;
}

// 解析 `fill`/`stroke` 的取值。
bool parsePaint(std::string_view text, SvgPaint& out) {
    const std::string_view value = trimSpace(text);
    if (value.empty()) {
        return false;
    }
    if (equalsIgnoreCase(value, "none")) {
        out = SvgPaint{};
        return true;
    }
    if (equalsIgnoreCase(value, "transparent")) {
        out.kind = SvgPaint::Kind::Solid;
        out.color = Color::fromSrgb(0.0f, 0.0f, 0.0f, 0.0f);
        return true;
    }
    if (equalsIgnoreCase(value, "currentcolor")) {
        out.kind = SvgPaint::Kind::CurrentColor;
        return true;
    }
    if (value.front() == '#') {
        Color color;
        if (!parseHexColor(value.substr(1), color)) {
            return false;
        }
        out.kind = SvgPaint::Kind::Solid;
        out.color = color;
        return true;
    }
    if (value.size() > 4 && equalsIgnoreCase(value.substr(0, 4), "rgb(") && value.back() == ')') {
        Color color;
        if (!parseRgbFunction(value.substr(4, value.size() - 5), color)) {
            return false;
        }
        out.kind = SvgPaint::Kind::Solid;
        out.color = color;
        return true;
    }
    if (value.size() > 5 && equalsIgnoreCase(value.substr(0, 5), "rgba(") && value.back() == ')') {
        Color color;
        if (!parseRgbFunction(value.substr(5, value.size() - 6), color)) {
            return false;
        }
        out.kind = SvgPaint::Kind::Solid;
        out.color = color;
        return true;
    }
    for (const NamedColor& named : kNamedColors) {
        if (equalsIgnoreCase(value, named.name)) {
            out.kind = SvgPaint::Kind::Solid;
            out.color = Color::fromArgb(named.argb);
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// 变换
// ---------------------------------------------------------------------------

// 解析 `url(#id)` 引用；不是该形式时返回空。
std::optional<std::string> parseUrlReference(std::string_view text) {
    const std::string_view value = trimSpace(text);
    if (value.size() < 6 || !equalsIgnoreCase(value.substr(0, 4), "url(") ||
        value.back() != ')') {
        return std::nullopt;
    }
    std::string_view inner = trimSpace(value.substr(4, value.size() - 5));
    if (!inner.empty() && (inner.front() == '"' || inner.front() == '\'')) {
        const char quote = inner.front();
        if (inner.size() < 2 || inner.back() != quote) {
            return std::nullopt;
        }
        inner = inner.substr(1, inner.size() - 2);
    }
    if (inner.empty() || inner.front() != '#') {
        return std::nullopt;
    }
    return std::string(inner.substr(1));
}

Transform2D matrixTransform(float a, float b, float c, float d, float e, float f) noexcept {
    return Transform2D{a, b, c, d, e, f};
}

bool parseTransformFunction(std::string_view name,
                            std::string_view body,
                            Transform2D& out) noexcept {
    std::array<float, 6> values{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    NumberScanner scanner{body, 0};
    std::size_t count = 0;
    while (count < values.size()) {
        float value = 0.0f;
        if (!scanner.number(value)) {
            break;
        }
        values[count] = value;
        ++count;
    }
    scanner.skipSeparators();
    if (!scanner.atEnd()) {
        return false;
    }
    if (name == "matrix") {
        if (count != 6) {
            return false;
        }
        out = matrixTransform(values[0], values[1], values[2], values[3], values[4], values[5]);
        return true;
    }
    if (name == "translate") {
        if (count != 1 && count != 2) {
            return false;
        }
        out = Transform2D::translation(Point{values[0], count == 2 ? values[1] : 0.0f});
        return true;
    }
    if (name == "scale") {
        if (count != 1 && count != 2) {
            return false;
        }
        out = Transform2D::scale(values[0], count == 2 ? values[1] : values[0]);
        return true;
    }
    if (name == "rotate") {
        if (count != 1 && count != 3) {
            return false;
        }
        const float radians = values[0] * kPi / 180.0f;
        const float cosine = std::cos(radians);
        const float sine = std::sin(radians);
        const Transform2D rotation = matrixTransform(cosine, sine, -sine, cosine, 0.0f, 0.0f);
        if (count == 1) {
            out = rotation;
        } else {
            out = Transform2D::translation(Point{values[1], values[2]})
                      .then(rotation)
                      .then(Transform2D::translation(Point{-values[1], -values[2]}));
        }
        return true;
    }
    if (name == "skewx" || name == "skewy") {
        if (count != 1) {
            return false;
        }
        const float tangent = std::tan(values[0] * kPi / 180.0f);
        out = name == "skewx" ? matrixTransform(1.0f, 0.0f, tangent, 1.0f, 0.0f, 0.0f)
                              : matrixTransform(1.0f, tangent, 0.0f, 1.0f, 0.0f, 0.0f);
        return true;
    }
    return false;
}

// 解析 `transform` 属性；空串返回单位变换。
bool parseTransformList(std::string_view text, Transform2D& out) {
    out = Transform2D::identity();
    std::size_t index = 0;
    while (index < text.size()) {
        while (index < text.size() && (isSpace(text[index]) || text[index] == ',')) {
            ++index;
        }
        if (index >= text.size()) {
            break;
        }
        const std::size_t nameStart = index;
        while (index < text.size() && ((text[index] >= 'a' && text[index] <= 'z') ||
                                       (text[index] >= 'A' && text[index] <= 'Z'))) {
            ++index;
        }
        if (index == nameStart) {
            return false;
        }
        const std::string name = lowerCase(text.substr(nameStart, index - nameStart));
        while (index < text.size() && isSpace(text[index])) {
            ++index;
        }
        if (index >= text.size() || text[index] != '(') {
            return false;
        }
        const std::size_t open = index;
        index = text.find(')', open + 1);
        if (index == std::string_view::npos) {
            return false;
        }
        const std::string_view body = text.substr(open + 1, index - open - 1);
        ++index;
        Transform2D single;
        if (!parseTransformFunction(name, body, single)) {
            return false;
        }
        // SVG 的变换列表按矩阵乘法从右往左作用：`translate(10) scale(2)` 先缩放再平移。
        // `then` 的语义是"先应用本变换再应用下一个"，因此新的一项要放在左侧。
        out = single.then(out);
    }
    return true;
}

// 变换的尺度因子：面积缩放的平方根，用于换算描边宽度与虚线长度。
float transformScale(const Transform2D& transform) noexcept {
    const float determinant = transform.m11 * transform.m22 - transform.m12 * transform.m21;
    const float scale = std::sqrt(std::abs(determinant));
    return std::isfinite(scale) ? scale : 1.0f;
}

// ---------------------------------------------------------------------------
// XML 词法与语法
// ---------------------------------------------------------------------------

struct XmlAttribute {
    std::string name;
    std::string value;
};

struct XmlNode {
    std::string name;
    std::vector<XmlAttribute> attributes;
    std::vector<XmlNode> children;
};

// 逐元素查找属性（名字已小写化）。
const std::string* findAttribute(const XmlNode& node, std::string_view name) noexcept {
    for (const XmlAttribute& attribute : node.attributes) {
        if (attribute.name == name) {
            return &attribute.value;
        }
    }
    return nullptr;
}

// 极简 XML 读取器：只处理元素、属性与注释，不展开 DTD 或自定义实体。
class XmlParser {
public:
    explicit XmlParser(std::string_view text) : text_(text) {}

    std::optional<XmlNode> parse() {
        // 跳过 UTF-8 BOM。
        if (text_.size() >= 3 && static_cast<unsigned char>(text_[0]) == 0xEF &&
            static_cast<unsigned char>(text_[1]) == 0xBB &&
            static_cast<unsigned char>(text_[2]) == 0xBF) {
            index_ = 3;
        }
        std::vector<XmlNode*> stack;
        std::optional<XmlNode> root;
        while (true) {
            skipText();
            if (index_ >= text_.size()) {
                break;
            }
            if (startsWith("</")) {
                if (!closeElement(stack)) {
                    return std::nullopt;
                }
                continue;
            }
            if (startsWith("<!--")) {
                if (!skipUntil("-->")) {
                    return std::nullopt;
                }
                continue;
            }
            if (startsWith("<![CDATA[")) {
                if (!skipUntil("]]>")) {
                    return std::nullopt;
                }
                continue;
            }
            if (startsWith("<?")) {
                if (!skipUntil("?>")) {
                    return std::nullopt;
                }
                continue;
            }
            if (startsWith("<!")) {
                error_ = startsWith("<!DOCTYPE") || startsWith("<!doctype")
                             ? "禁用 DTD 与实体展开"
                             : "不支持的 XML 声明";
                return std::nullopt;
            }
            if (text_[index_] != '<') {
                error_ = "标签之外出现无法识别的内容";
                return std::nullopt;
            }
            XmlNode node;
            bool selfClosed = false;
            if (!openElement(node, selfClosed)) {
                return std::nullopt;
            }
            if (stack.empty()) {
                if (root.has_value()) {
                    error_ = "文档包含多个根元素";
                    return std::nullopt;
                }
                root = std::move(node);
                if (!selfClosed) {
                    stack.push_back(&*root);
                }
                continue;
            }
            XmlNode* parent = stack.back();
            parent->children.push_back(std::move(node));
            if (!selfClosed) {
                stack.push_back(&parent->children.back());
            }
        }
        if (!stack.empty()) {
            error_ = "元素未闭合";
            return std::nullopt;
        }
        if (!root.has_value()) {
            error_ = "没有根元素";
            return std::nullopt;
        }
        return root;
    }

    const std::string& error() const noexcept { return error_; }

private:
    bool startsWith(std::string_view token) const noexcept {
        return text_.size() - index_ >= token.size() &&
               text_.compare(index_, token.size(), token) == 0;
    }

    bool skipUntil(std::string_view token) {
        const std::size_t found = text_.find(token, index_ + 1);
        if (found == std::string_view::npos) {
            error_ = "未闭合的标记";
            return false;
        }
        index_ = found + token.size();
        return true;
    }

    void skipText() noexcept {
        while (index_ < text_.size() && text_[index_] != '<') {
            ++index_;
        }
    }

    bool readName(std::string& out) {
        const std::size_t start = index_;
        while (index_ < text_.size()) {
            const char value = text_[index_];
            const bool valid = (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
                               (value >= '0' && value <= '9') || value == '_' || value == '-' ||
                               value == ':' || value == '.';
            if (!valid) {
                break;
            }
            ++index_;
        }
        if (index_ == start) {
            return false;
        }
        out = localName(text_.substr(start, index_ - start));
        return !out.empty();
    }

    bool openElement(XmlNode& node, bool& selfClosed) {
        ++index_;
        if (!readName(node.name)) {
            error_ = "缺少标签名";
            return false;
        }
        if (++elements_ > kMaxElements) {
            error_ = "元素数量超过上限";
            return false;
        }
        while (true) {
            while (index_ < text_.size() && isSpace(text_[index_])) {
                ++index_;
            }
            if (index_ >= text_.size()) {
                error_ = "标签未结束";
                return false;
            }
            if (text_.compare(index_, 2, "/>") == 0) {
                index_ += 2;
                selfClosed = true;
                return true;
            }
            if (text_[index_] == '>') {
                ++index_;
                selfClosed = false;
                return true;
            }
            XmlAttribute attribute;
            const std::size_t start = index_;
            while (index_ < text_.size() && text_[index_] != '=' && !isSpace(text_[index_]) &&
                   text_[index_] != '>' && text_[index_] != '/') {
                ++index_;
            }
            if (index_ == start) {
                error_ = "属性名无效";
                return false;
            }
            attribute.name = localName(text_.substr(start, index_ - start));
            while (index_ < text_.size() && isSpace(text_[index_])) {
                ++index_;
            }
            if (index_ >= text_.size() || text_[index_] != '=') {
                error_ = "属性缺少等号";
                return false;
            }
            ++index_;
            while (index_ < text_.size() && isSpace(text_[index_])) {
                ++index_;
            }
            if (index_ >= text_.size() || (text_[index_] != '"' && text_[index_] != '\'')) {
                error_ = "属性值缺少引号";
                return false;
            }
            const char quote = text_[index_++];
            const std::size_t valueStart = index_;
            while (index_ < text_.size() && text_[index_] != quote) {
                ++index_;
            }
            if (index_ >= text_.size()) {
                error_ = "属性值未闭合";
                return false;
            }
            const std::string_view raw = text_.substr(valueStart, index_ - valueStart);
            ++index_;
            if (!decodeEntities(raw, attribute.value)) {
                error_ = "属性值含不支持的实体";
                return false;
            }
            node.attributes.push_back(std::move(attribute));
        }
    }

    bool closeElement(std::vector<XmlNode*>& stack) {
        index_ += 2;
        std::string name;
        if (!readName(name)) {
            error_ = "结束标签缺少名字";
            return false;
        }
        while (index_ < text_.size() && isSpace(text_[index_])) {
            ++index_;
        }
        if (index_ >= text_.size() || text_[index_] != '>') {
            error_ = "结束标签未闭合";
            return false;
        }
        ++index_;
        if (stack.empty()) {
            error_ = "多余的结束标签";
            return false;
        }
        if (stack.back()->name != name) {
            error_ = "结束标签与开始标签不匹配";
            return false;
        }
        stack.pop_back();
        return true;
    }

    std::string_view text_;
    std::size_t index_ = 0;
    std::size_t elements_ = 0;
    std::string error_;
};

// ---------------------------------------------------------------------------
// 样式
// ---------------------------------------------------------------------------

struct Style {
    SvgPaint fill{SvgPaint::Kind::Solid, Color::fromArgb(0xFF000000)};
    float fillOpacity = 1.0f;
    SvgPaint stroke{};
    float strokeOpacity = 1.0f;
    float strokeWidth = 1.0f;
    LineCap cap = LineCap::Butt;
    LineJoin join = LineJoin::Miter;
    float miterLimit = 4.0f;
    std::vector<float> dash;
    float dashOffset = 0.0f;
    FillRule rule = FillRule::NonZero;
    bool nonScalingStroke = false;
    bool visible = true;
    // 元素自身声明的 `color`：把 currentColor 固化成这个颜色。
    std::optional<Color> color;
    // `clip-path="url(#id)"` 引用的裁剪定义；clip-path 不继承，逐元素清空。
    std::string clipRef;
};

void applyDashArray(Style& style, std::string_view value, std::vector<std::string>& warnings) {
    if (equalsIgnoreCase(trimSpace(value), "none")) {
        style.dash.clear();
        return;
    }
    NumberScanner scanner{value, 0};
    std::vector<float> pattern;
    float entry = 0.0f;
    while (scanner.number(entry)) {
        if (!(entry >= 0.0f)) {
            warnings.push_back("stroke-dasharray 含负值，已按实线处理");
            style.dash.clear();
            return;
        }
        pattern.push_back(entry);
    }
    scanner.skipSeparators();
    if (!scanner.atEnd()) {
        warnings.push_back("stroke-dasharray 含无法解析的内容，已按实线处理");
        style.dash.clear();
        return;
    }
    if (pattern.size() == 1) {
        pattern.push_back(pattern.front());
    }
    style.dash = std::move(pattern);
}

// 应用一条样式声明；`opacity`/`display`/`transform` 由调用方单独处理。
void applyProperty(Style& style,
                   bool& hidden,
                   std::string_view rawName,
                   std::string_view rawValue,
                   std::vector<std::string>& warnings,
                   const std::unordered_map<std::string, std::shared_ptr<const SvgGradient>>&
                       gradients) {
    const std::string name = lowerCase(trimSpace(rawName));
    std::string_view value = trimSpace(rawValue);
    // 去掉 `!important`：本框架没有级联层。
    const std::size_t important = value.find("!important");
    if (important != std::string_view::npos) {
        value = trimSpace(value.substr(0, important));
    }
    if (name == "fill" || name == "stroke") {
        SvgPaint paint;
        if (const std::optional<std::string> id = parseUrlReference(value)) {
            const auto found = gradients.find(*id);
            if (found == gradients.end()) {
                warnings.push_back("引用了不存在的渐变 #" + *id + "，已按 none 处理");
                paint = SvgPaint{};
            } else {
                paint.kind = SvgPaint::Kind::Gradient;
                paint.gradient = found->second;
            }
        } else if (!parsePaint(value, paint)) {
            warnings.push_back("无法解析 " + name + " 的取值: " + std::string(value));
            return;
        }
        if (name == "fill") {
            style.fill = paint;
        } else {
            style.stroke = paint;
        }
        return;
    }
    if (name == "clip-path") {
        const std::optional<std::string> id = parseUrlReference(value);
        style.clipRef = id.has_value() ? *id : std::string{};
        return;
    }
    if (name == "clip-rule") {
        // 裁剪几何与填充共用一套绕数规则。
        if (equalsIgnoreCase(value, "evenodd")) {
            style.rule = FillRule::EvenOdd;
        } else if (equalsIgnoreCase(value, "nonzero")) {
            style.rule = FillRule::NonZero;
        }
        return;
    }
    if (name == "fill-opacity") {
        float parsed = 0.0f;
        if (parseLength(value, 1.0f, parsed)) {
            style.fillOpacity = std::clamp(parsed, 0.0f, 1.0f);
        }
    } else if (name == "fill-rule") {
        if (equalsIgnoreCase(value, "evenodd")) {
            style.rule = FillRule::EvenOdd;
        } else if (equalsIgnoreCase(value, "nonzero")) {
            style.rule = FillRule::NonZero;
        }
    } else if (name == "stroke-opacity") {
        float parsed = 0.0f;
        if (parseLength(value, 1.0f, parsed)) {
            style.strokeOpacity = std::clamp(parsed, 0.0f, 1.0f);
        }
    } else if (name == "stroke-width") {
        float parsed = 0.0f;
        if (parseLength(value, 1.0f, parsed) && parsed >= 0.0f) {
            style.strokeWidth = parsed;
        }
    } else if (name == "stroke-linecap") {
        if (equalsIgnoreCase(value, "round")) {
            style.cap = LineCap::Round;
        } else if (equalsIgnoreCase(value, "square")) {
            style.cap = LineCap::Square;
        } else {
            style.cap = LineCap::Butt;
        }
    } else if (name == "stroke-linejoin") {
        if (equalsIgnoreCase(value, "round")) {
            style.join = LineJoin::Round;
        } else if (equalsIgnoreCase(value, "bevel")) {
            style.join = LineJoin::Bevel;
        } else {
            style.join = LineJoin::Miter;
        }
    } else if (name == "stroke-miterlimit") {
        float parsed = 0.0f;
        if (parseLength(value, 1.0f, parsed) && parsed > 0.0f) {
            style.miterLimit = parsed;
        }
    } else if (name == "stroke-dasharray") {
        applyDashArray(style, value, warnings);
    } else if (name == "stroke-dashoffset") {
        float parsed = 0.0f;
        if (parseLength(value, 1.0f, parsed)) {
            style.dashOffset = parsed;
        }
    } else if (name == "vector-effect") {
        style.nonScalingStroke = equalsIgnoreCase(value, "non-scaling-stroke");
    } else if (name == "display") {
        hidden = equalsIgnoreCase(value, "none");
    } else if (name == "visibility") {
        style.visible =
            !equalsIgnoreCase(value, "hidden") && !equalsIgnoreCase(value, "collapse");
    } else if (name == "color") {
        SvgPaint paint;
        if (parsePaint(value, paint) && paint.kind == SvgPaint::Kind::Solid) {
            style.color = paint.color;
        }
    }
}

// 呈现属性先应用，`style` 属性随后覆盖（行内样式优先级更高）。
void applyElementStyle(const XmlNode& node,
                       Style& style,
                       bool& hidden,
                       std::vector<std::string>& warnings,
                       const std::unordered_map<std::string,
                                                std::shared_ptr<const SvgGradient>>& gradients) {
    for (const XmlAttribute& attribute : node.attributes) {
        if (attribute.name == "style") {
            continue;
        }
        applyProperty(style, hidden, attribute.name, attribute.value, warnings, gradients);
    }
    const std::string* inlineStyle = findAttribute(node, "style");
    if (inlineStyle == nullptr) {
        return;
    }
    std::string_view text = *inlineStyle;
    while (!text.empty()) {
        const std::size_t semicolon = text.find(';');
        const std::string_view declaration =
            semicolon == std::string_view::npos ? text : text.substr(0, semicolon);
        text = semicolon == std::string_view::npos ? std::string_view{}
                                                  : text.substr(semicolon + 1);
        const std::size_t colon = declaration.find(':');
        if (colon == std::string_view::npos) {
            continue;
        }
        applyProperty(style, hidden, declaration.substr(0, colon),
                      declaration.substr(colon + 1), warnings, gradients);
    }
}

// ---------------------------------------------------------------------------
// 形状构造
// ---------------------------------------------------------------------------

// 百分比换算用的参照尺寸。
struct LengthContext {
    float width = 0.0f;
    float height = 0.0f;
    float diagonal = 0.0f;
};

LengthContext makeContext(Rect viewBox) noexcept {
    LengthContext context;
    context.width = viewBox.width;
    context.height = viewBox.height;
    context.diagonal =
        std::sqrt((context.width * context.width + context.height * context.height) / 2.0f);
    return context;
}

bool readLength(const XmlNode& node, std::string_view name, float reference, float& out) {
    const std::string* text = findAttribute(node, name);
    if (text == nullptr) {
        return false;
    }
    return parseLength(*text, reference, out);
}

float lengthOr(const XmlNode& node, std::string_view name, float reference, float fallback) {
    float value = 0.0f;
    return readLength(node, name, reference, value) ? value : fallback;
}

bool parsePointList(std::string_view text, std::vector<Point>& out) {
    out.clear();
    NumberScanner scanner{text, 0};
    float x = 0.0f;
    while (scanner.number(x)) {
        float y = 0.0f;
        if (!scanner.number(y)) {
            break;
        }
        out.push_back(Point{x, y});
    }
    scanner.skipSeparators();
    return scanner.atEnd();
}

// 构造元素的几何，坐标为元素自身坐标系（尚未应用 `transform`）。
std::optional<Shape> buildShape(const XmlNode& node,
                                const Style& style,
                                const LengthContext& context,
                                std::vector<std::string>& warnings) {
    const std::string& name = node.name;
    if (name == "path") {
        const std::string* data = findAttribute(node, "d");
        if (data == nullptr || trimSpace(*data).empty()) {
            warnings.push_back("<path> 缺少 d 属性，已跳过");
            return std::nullopt;
        }
        const Result<PathShape> parsed = PathShape::parse(*data);
        if (!parsed.hasValue()) {
            warnings.push_back("<path> 的 d 属性无法解析，已跳过");
            return std::nullopt;
        }
        PathShape geometry = parsed.value();
        geometry.fillRule = style.rule;
        return static_cast<Shape>(geometry);
    }
    if (name == "rect") {
        float width = 0.0f;
        float height = 0.0f;
        if (!readLength(node, "width", context.width, width) ||
            !readLength(node, "height", context.height, height) || !(width > 0.0f) ||
            !(height > 0.0f)) {
            warnings.push_back("<rect> 的宽高无效，已跳过");
            return std::nullopt;
        }
        float radiusX = lengthOr(node, "rx", context.width, -1.0f);
        float radiusY = lengthOr(node, "ry", context.height, -1.0f);
        if (radiusX < 0.0f) {
            radiusX = radiusY < 0.0f ? 0.0f : radiusY;
        }
        if (radiusY < 0.0f) {
            radiusY = radiusX;
        }
        const float radius =
            std::clamp((std::min)(radiusX, radiusY), 0.0f, (std::min)(width, height) * 0.5f);
        const float x = lengthOr(node, "x", context.width, 0.0f);
        const float y = lengthOr(node, "y", context.height, 0.0f);
        BoxShape box;
        box.size = Size{width, height};
        box.corners = CornerRadii::uniform(radius);
        return static_cast<Shape>(box).transformed(Transform2D::translation(Point{x, y}));
    }
    if (name == "circle") {
        float radius = 0.0f;
        if (!readLength(node, "r", context.diagonal, radius) || !(radius > 0.0f)) {
            warnings.push_back("<circle> 的半径无效，已跳过");
            return std::nullopt;
        }
        const float cx = lengthOr(node, "cx", context.width, 0.0f);
        const float cy = lengthOr(node, "cy", context.height, 0.0f);
        EllipseShape ellipse;
        ellipse.bounds = Rect{cx - radius, cy - radius, radius * 2.0f, radius * 2.0f};
        return static_cast<Shape>(ellipse);
    }
    if (name == "ellipse") {
        float radiusX = 0.0f;
        float radiusY = 0.0f;
        if (!readLength(node, "rx", context.width, radiusX) ||
            !readLength(node, "ry", context.height, radiusY) || !(radiusX > 0.0f) ||
            !(radiusY > 0.0f)) {
            warnings.push_back("<ellipse> 的半径无效，已跳过");
            return std::nullopt;
        }
        const float cx = lengthOr(node, "cx", context.width, 0.0f);
        const float cy = lengthOr(node, "cy", context.height, 0.0f);
        EllipseShape ellipse;
        ellipse.bounds = Rect{cx - radiusX, cy - radiusY, radiusX * 2.0f, radiusY * 2.0f};
        return static_cast<Shape>(ellipse);
    }
    if (name == "line") {
        const Point from{lengthOr(node, "x1", context.width, 0.0f),
                         lengthOr(node, "y1", context.height, 0.0f)};
        const Point to{lengthOr(node, "x2", context.width, 0.0f),
                       lengthOr(node, "y2", context.height, 0.0f)};
        if (from.x == to.x && from.y == to.y) {
            warnings.push_back("<line> 的两个端点重合，已跳过");
            return std::nullopt;
        }
        PathShape geometry;
        geometry.fillRule = style.rule;
        geometry.figures.push_back(
            PathFigure{.startPoint = from, .segments = {LineSegment{to}}, .isClosed = false});
        return static_cast<Shape>(geometry);
    }
    if (name == "polyline" || name == "polygon") {
        const std::string* data = findAttribute(node, "points");
        std::vector<Point> points;
        if (data == nullptr || !parsePointList(*data, points) || points.size() < 2) {
            warnings.push_back("<" + name + "> 的 points 无效，已跳过");
            return std::nullopt;
        }
        PathFigure figure;
        figure.startPoint = points.front();
        for (std::size_t index = 1; index < points.size(); ++index) {
            figure.segments.push_back(LineSegment{points[index]});
        }
        figure.isClosed = name == "polygon";
        PathShape geometry;
        geometry.fillRule = style.rule;
        geometry.figures.push_back(std::move(figure));
        return static_cast<Shape>(geometry);
    }
    return std::nullopt;
}

bool isShapeElement(const std::string& name) noexcept {
    return name == "path" || name == "rect" || name == "circle" || name == "ellipse" ||
           name == "line" || name == "polyline" || name == "polygon";
}

// 只作为定义存在、不参与绘制的容器。
bool isDefinitionElement(const std::string& name) noexcept {
    return name == "defs" || name == "clippath" || name == "mask" || name == "symbol" ||
           name == "pattern" || name == "lineargradient" || name == "radialgradient" ||
           name == "filter" || name == "style" || name == "title" || name == "desc" ||
           name == "metadata" || name == "marker";
}

// ---------------------------------------------------------------------------
// 渐变与裁剪定义
// ---------------------------------------------------------------------------

// 读取属性值，内联 `style` 优先。
std::optional<std::string> propertyValue(const XmlNode& node, std::string_view name) {
    if (const std::string* style = findAttribute(node, "style")) {
        std::string_view text = *style;
        while (!text.empty()) {
            const std::size_t semicolon = text.find(';');
            const std::string_view declaration =
                semicolon == std::string_view::npos ? text : text.substr(0, semicolon);
            text = semicolon == std::string_view::npos ? std::string_view{}
                                                      : text.substr(semicolon + 1);
            const std::size_t colon = declaration.find(':');
            if (colon == std::string_view::npos) {
                continue;
            }
            if (equalsIgnoreCase(trimSpace(declaration.substr(0, colon)), name)) {
                return std::string(trimSpace(declaration.substr(colon + 1)));
            }
        }
    }
    if (const std::string* value = findAttribute(node, name)) {
        return *value;
    }
    return std::nullopt;
}

const std::unordered_map<std::string, std::shared_ptr<const SvgGradient>>& noGradients() {
    static const std::unordered_map<std::string, std::shared_ptr<const SvgGradient>> empty;
    return empty;
}

std::shared_ptr<const SvgGradient> parseGradient(const XmlNode& node,
                                                 const LengthContext& context,
                                                 std::vector<std::string>& warnings) {
    auto gradient = std::make_shared<SvgGradient>();
    gradient->kind =
        node.name == "radialgradient" ? SvgGradient::Kind::Radial : SvgGradient::Kind::Linear;
    std::string units = "objectBoundingBox";
    if (const std::string* text = findAttribute(node, "gradientunits")) {
        units = *text;
    }
    gradient->userSpace = equalsIgnoreCase(trimSpace(units), "userSpaceOnUse");
    // 归一化坐标的参照是 1；用户坐标用根视口的宽高。
    const float refX =
        gradient->userSpace ? ((context.width > 0.0f) ? context.width : 1.0f) : 1.0f;
    const float refY =
        gradient->userSpace ? ((context.height > 0.0f) ? context.height : 1.0f) : 1.0f;
    const auto lengthAttribute = [&node](std::string_view name, float reference, float fallback) {
        const std::string* text = findAttribute(node, name);
        float value = 0.0f;
        if (text != nullptr && parseLength(*text, reference, value)) {
            return value;
        }
        return fallback;
    };
    if (gradient->kind == SvgGradient::Kind::Linear) {
        gradient->start =
            Point{lengthAttribute("x1", refX, 0.0f), lengthAttribute("y1", refY, 0.0f)};
        gradient->end = Point{lengthAttribute("x2", refX, refX), lengthAttribute("y2", refY, 0.0f)};
    } else {
        gradient->center = Point{lengthAttribute("cx", refX, refX * 0.5f),
                                 lengthAttribute("cy", refY, refY * 0.5f)};
        gradient->origin = Point{lengthAttribute("fx", refX, gradient->center.x),
                                 lengthAttribute("fy", refY, gradient->center.y)};
        const float radius =
            lengthAttribute("r", (refX + refY) * 0.5f, (refX + refY) * 0.25f);
        gradient->radius = Size{radius, radius};
    }
    if (const std::string* text = findAttribute(node, "gradienttransform")) {
        Transform2D transform;
        if (parseTransformList(*text, transform)) {
            gradient->transform = transform;
        } else {
            warnings.push_back("gradientTransform 无法解析，已忽略");
        }
    }
    if (const std::string* text = findAttribute(node, "spreadmethod")) {
        const std::string_view value = trimSpace(*text);
        if (equalsIgnoreCase(value, "repeat")) {
            gradient->spread = GradientSpread::Repeat;
        } else if (equalsIgnoreCase(value, "reflect")) {
            gradient->spread = GradientSpread::Mirror;
        }
    }
    for (const XmlNode& child : node.children) {
        if (child.name != "stop") {
            continue;
        }
        GradientStop stop;
        if (const std::optional<std::string> offset = propertyValue(child, "offset")) {
            float parsed = 0.0f;
            if (parseLength(*offset, 1.0f, parsed)) {
                stop.offset = std::clamp(parsed, 0.0f, 1.0f);
            }
        }
        if (const std::optional<std::string> text = propertyValue(child, "stop-color")) {
            SvgPaint paint;
            if (parsePaint(*text, paint) && paint.kind == SvgPaint::Kind::Solid) {
                stop.color = paint.color;
            }
        }
        if (const std::optional<std::string> text = propertyValue(child, "stop-opacity")) {
            float parsed = 0.0f;
            if (parseLength(*text, 1.0f, parsed)) {
                stop.color.a *= std::clamp(parsed, 0.0f, 1.0f);
            }
        }
        gradient->stops.push_back(stop);
    }
    if (gradient->stops.empty()) {
        warnings.push_back("渐变没有色标，已按 none 处理");
        return nullptr;
    }
    return gradient;
}

// 裁剪定义：几何 + 坐标系。
struct ClipDefinition {
    Shape shape;                    ///< 裁剪几何。
    bool objectBoundingBox = false; ///< `clipPathUnits="objectBoundingBox"`。
};

// 读取元素的 `transform` 属性；解析失败时留下告警并返回单位变换。
Transform2D attributeTransformOf(const XmlNode& node, std::vector<std::string>& warnings) {
    const std::string* text = findAttribute(node, "transform");
    if (text == nullptr) {
        return Transform2D::identity();
    }
    Transform2D transform;
    if (!parseTransformList(*text, transform)) {
        warnings.push_back("<" + node.name + "> 的 transform 无法解析，已忽略");
        return Transform2D::identity();
    }
    return transform;
}

ClipDefinition parseClipPath(const XmlNode& node,
                             const LengthContext& context,
                             std::vector<std::string>& warnings) {
    ClipDefinition definition;
    if (const std::string* units = findAttribute(node, "clippathunits")) {
        definition.objectBoundingBox =
            equalsIgnoreCase(trimSpace(*units), "objectBoundingBox");
    }
    for (const XmlNode& child : node.children) {
        if (!isShapeElement(child.name)) {
            continue;
        }
        Style style;
        bool hidden = false;
        style.fill = SvgPaint{SvgPaint::Kind::Solid, Color::fromArgb(0xFF000000)};
        applyElementStyle(child, style, hidden, warnings, noGradients());
        const auto shape = buildShape(child, style, context, warnings);
        if (!shape.has_value() || shape->isEmpty()) {
            continue;
        }
        Shape placed = shape->transformed(attributeTransformOf(child, warnings));
        definition.shape =
            definition.shape.isEmpty() ? placed : (definition.shape | placed);
    }
    return definition;
}

// ---------------------------------------------------------------------------
// 编译器
// ---------------------------------------------------------------------------

class Compiler {
public:
    std::shared_ptr<detail::SvgData> compile(const XmlNode& root) {
        auto data = std::make_shared<detail::SvgData>();
        data_ = data.get();
        if (root.name != "svg") {
            data_->warnings.push_back("根元素不是 <svg>，按 <svg> 处理");
        }
        context_ = rootContext(root);
        parseRootSize(root);
        collectDefinitions(root);
        Style style;
        bool hidden = false;
        applyElementStyle(root, style, hidden, data_->warnings, gradients_);
        Transform2D transform = Transform2D::identity();
        const std::string* transformText = findAttribute(root, "transform");
        if (transformText != nullptr && !parseTransformList(*transformText, transform)) {
            data_->warnings.push_back("根元素的 transform 无法解析，已忽略");
            transform = Transform2D::identity();
        }
        const float opacity = attributeOpacity(root);
        if (!hidden) {
            for (const XmlNode& child : root.children) {
                compileElement(child, style, transform, opacity, 1, Shape{});
            }
        }
        data_->contentBounds = unionBounds();
        return data;
    }

private:
    // 先收集全文档的渐变与裁剪定义：它们可能出现在引用点之后。
    void collectDefinitions(const XmlNode& node) {
        const std::string* id = findAttribute(node, "id");
        if (id != nullptr && !id->empty()) {
            if (node.name == "lineargradient" || node.name == "radialgradient") {
                if (auto gradient = parseGradient(node, context_, data_->warnings)) {
                    gradients_[*id] = std::move(gradient);
                }
            } else if (node.name == "clippath") {
                clips_[*id] = parseClipPath(node, context_, data_->warnings);
            }
        }
        for (const XmlNode& child : node.children) {
            collectDefinitions(child);
        }
    }

    // 把裁剪定义换算到文档空间；解析失败或坐标系数不支持时返回已继承的裁剪。
    Shape resolveClip(const Style& style,
                      const Transform2D& transform,
                      const Rect& localBounds,
                      const Shape& inherited) {
        if (style.clipRef.empty()) {
            return inherited;
        }
        const auto found = clips_.find(style.clipRef);
        if (found == clips_.end()) {
            data_->warnings.push_back("引用了不存在的裁剪 #" + style.clipRef + "，已忽略");
            return inherited;
        }
        Shape local = found->second.shape;
        if (found->second.objectBoundingBox) {
            // 归一化坐标按被引用元素的包围盒展开。
            if (localBounds.isEmpty()) {
                data_->warnings.push_back("objectBoundingBox 裁剪没有可用的包围盒，已忽略");
                return inherited;
            }
            local = local.transformed(Transform2D::scale(localBounds.width, localBounds.height)
                                          .then(Transform2D::translation(
                                              Point{localBounds.x, localBounds.y})));
        }
        const Shape document = local.transformed(transform);
        return inherited.isEmpty() ? document : (inherited & document);
    }

    // 根元素的 viewBox 决定百分比参照；没有 viewBox 时用 width/height。
    LengthContext rootContext(const XmlNode& root) {
        Rect viewBox;
        if (parseViewBox(root, viewBox)) {
            data_->declaredViewBox = viewBox;
            return makeContext(viewBox);
        }
        float width = 0.0f;
        float height = 0.0f;
        const bool hasWidth = readLength(root, "width", 1.0f, width) && width > 0.0f;
        const bool hasHeight = readLength(root, "height", 1.0f, height) && height > 0.0f;
        if (hasWidth && hasHeight) {
            return makeContext(Rect{0.0f, 0.0f, width, height});
        }
        return LengthContext{};
    }

    static bool parseViewBox(const XmlNode& root, Rect& out) {
        const std::string* text = findAttribute(root, "viewbox");
        if (text == nullptr) {
            return false;
        }
        NumberScanner scanner{*text, 0};
        std::array<float, 4> values{0.0f, 0.0f, 0.0f, 0.0f};
        for (std::size_t index = 0; index < values.size(); ++index) {
            if (!scanner.number(values[index])) {
                return false;
            }
        }
        scanner.skipSeparators();
        if (!scanner.atEnd() || !(values[2] > 0.0f) || !(values[3] > 0.0f)) {
            return false;
        }
        out = Rect{values[0], values[1], values[2], values[3]};
        return true;
    }

    void parseRootSize(const XmlNode& root) {
        float width = 0.0f;
        float height = 0.0f;
        const bool hasWidth = readLength(root, "width", context_.width, width) && width > 0.0f;
        const bool hasHeight =
            readLength(root, "height", context_.height, height) && height > 0.0f;
        if (hasWidth || hasHeight) {
            data_->declaredSize = Size{hasWidth ? width : context_.width,
                                       hasHeight ? height : context_.height};
            data_->hasDeclaredSize = true;
        }
        if (const std::string* text = findAttribute(root, "preserveaspectratio")) {
            data_->aspectRatio = parseAspectRatio(*text);
        }
    }

    static SvgAspectRatio parseAspectRatio(std::string_view text) {
        SvgAspectRatio ratio;
        const std::string_view rest = trimSpace(text);
        if (rest.empty()) {
            return ratio;
        }
        const std::size_t space = rest.find_first_of(" \t");
        const std::string_view alignText = rest.substr(0, space);
        const std::string_view modeText =
            space == std::string_view::npos ? std::string_view{} : trimSpace(rest.substr(space));
        if (equalsIgnoreCase(alignText, "none")) {
            ratio.align = SvgAlign::None;
            return ratio;
        }
        struct AlignEntry {
            std::string_view name;
            SvgAlign align;
        };
        constexpr std::array<AlignEntry, 9> kAlignments{{
            {"xMinYMin", SvgAlign::MinMin}, {"xMidYMin", SvgAlign::MidMin},
            {"xMaxYMin", SvgAlign::MaxMin}, {"xMinYMid", SvgAlign::MinMid},
            {"xMidYMid", SvgAlign::MidMid}, {"xMaxYMid", SvgAlign::MaxMid},
            {"xMinYMax", SvgAlign::MinMax}, {"xMidYMax", SvgAlign::MidMax},
            {"xMaxYMax", SvgAlign::MaxMax},
        }};
        for (const AlignEntry& entry : kAlignments) {
            if (equalsIgnoreCase(alignText, entry.name)) {
                ratio.align = entry.align;
                break;
            }
        }
        ratio.slice = equalsIgnoreCase(modeText, "slice");
        return ratio;
    }

    float attributeOpacity(const XmlNode& node) const {
        float value = 1.0f;
        if (const std::string* text = findAttribute(node, "opacity")) {
            float parsed = 0.0f;
            if (parseLength(*text, 1.0f, parsed)) {
                value = std::clamp(parsed, 0.0f, 1.0f);
            }
        }
        return value;
    }

    Transform2D attributeTransform(const XmlNode& node) {
        const std::string* text = findAttribute(node, "transform");
        if (text == nullptr) {
            return Transform2D::identity();
        }
        Transform2D transform;
        if (!parseTransformList(*text, transform)) {
            data_->warnings.push_back("<" + node.name + "> 的 transform 无法解析，已忽略");
            return Transform2D::identity();
        }
        return transform;
    }

    void compileElement(const XmlNode& node,
                        const Style& parentStyle,
                        const Transform2D& parentTransform,
                        float parentOpacity,
                        std::size_t depth,
                        const Shape& inheritedClip) {
        if (depth > kMaxDepth) {
            data_->warnings.push_back("嵌套深度超过上限，已跳过 <" + node.name + ">");
            return;
        }
        if (isDefinitionElement(node.name)) {
            return;
        }
        Style style = parentStyle;
        // `opacity`、`display` 与 `clip-path` 不继承；`color` 否则沿用祖先。
        style.clipRef.clear();
        bool hidden = false;
        applyElementStyle(node, style, hidden, data_->warnings, gradients_);
        if (hidden) {
            return;
        }
        const Transform2D transform = parentTransform.then(attributeTransform(node));
        if (node.name == "g" || node.name == "svg") {
            const float opacity = parentOpacity * attributeOpacity(node);
            // 组上的 objectBoundingBox 裁剪需要子元素的并集包围盒，暂不支持。
            Shape clip = inheritedClip;
            if (!style.clipRef.empty()) {
                const auto found = clips_.find(style.clipRef);
                if (found != clips_.end() && found->second.objectBoundingBox) {
                    data_->warnings.push_back(
                        "组上的 objectBoundingBox 裁剪暂不支持，已忽略");
                } else {
                    clip = resolveClip(style, transform, Rect{}, inheritedClip);
                }
            }
            for (const XmlNode& child : node.children) {
                compileElement(child, style, transform, opacity, depth + 1, clip);
            }
            return;
        }
        if (node.name == "mask" || node.name == "pattern") {
            data_->warnings.push_back("<" + node.name + "> 暂不支持，已忽略");
            return;
        }
        if (node.name == "use" || node.name == "text" || node.name == "image" ||
            node.name == "foreignobject" || node.name == "script") {
            data_->warnings.push_back("<" + node.name + "> 暂不支持，已跳过");
            return;
        }
        if (!isShapeElement(node.name)) {
            data_->warnings.push_back("忽略未知元素 <" + node.name + ">");
            return;
        }
        if (!style.visible) {
            return;
        }
        if (style.fill.isNone() && (style.stroke.isNone() || !(style.strokeWidth > 0.0f))) {
            return;
        }
        const auto shape = buildShape(node, style, context_, data_->warnings);
        if (!shape.has_value() || shape->isEmpty()) {
            return;
        }
        const Shape clip = resolveClip(style, transform, shape->bounds(), inheritedClip);
        emit(*shape, style, transform, parentOpacity * attributeOpacity(node), clip);
    }

    void emit(const Shape& shape,
              const Style& style,
              const Transform2D& transform,
              float opacity,
              const Shape& clip) {
        if (!(opacity > 0.0f)) {
            return;
        }
        const float scale = transformScale(transform);
        const float widthScale = style.nonScalingStroke ? 1.0f : scale;
        SvgItem item;
        item.shape = shape.transformed(transform);
        item.fill = style.fill;
        item.fillOpacity = style.fillOpacity;
        item.stroke = style.stroke;
        item.strokeOpacity = style.strokeOpacity;
        item.strokeStyle.width = style.strokeWidth * widthScale;
        item.strokeStyle.cap = style.cap;
        item.strokeStyle.join = style.join;
        item.strokeStyle.miterLimit = style.miterLimit;
        item.strokeStyle.scaling = style.nonScalingStroke ? StrokeScaling::NonScaling
                                                          : StrokeScaling::ScaleWithShape;
        item.strokeStyle.dash.pattern.clear();
        item.strokeStyle.dash.pattern.reserve(style.dash.size());
        for (const float entry : style.dash) {
            item.strokeStyle.dash.pattern.push_back(entry * widthScale);
        }
        item.strokeStyle.dash.offset = style.dashOffset * widthScale;
        item.clip = clip;
        item.opacity = opacity;
        // 元素自己声明了 `color` 时，currentColor 可以就地固化。
        if (style.color.has_value()) {
            if (item.fill.kind == SvgPaint::Kind::CurrentColor) {
                item.fill.kind = SvgPaint::Kind::Solid;
                item.fill.color = *style.color;
            }
            if (item.stroke.kind == SvgPaint::Kind::CurrentColor) {
                item.stroke.kind = SvgPaint::Kind::Solid;
                item.stroke.color = *style.color;
            }
        }
        data_->items.push_back(std::move(item));
    }

    Rect unionBounds() const {
        Rect bounds;
        bool first = true;
        for (const SvgItem& item : data_->items) {
            const Rect itemBounds = item.shape.bounds();
            if (!(itemBounds.width > 0.0f) && !(itemBounds.height > 0.0f)) {
                continue;
            }
            if (first) {
                bounds = itemBounds;
                first = false;
                continue;
            }
            const float left = (std::min)(bounds.x, itemBounds.x);
            const float top = (std::min)(bounds.y, itemBounds.y);
            const float right = (std::max)(bounds.right(), itemBounds.right());
            const float bottom = (std::max)(bounds.bottom(), itemBounds.bottom());
            bounds = Rect{left, top, right - left, bottom - top};
        }
        return bounds;
    }

    detail::SvgData* data_ = nullptr;
    LengthContext context_;
    std::unordered_map<std::string, std::shared_ptr<const SvgGradient>> gradients_;
    std::unordered_map<std::string, ClipDefinition> clips_;
};

} // namespace

Result<SvgDocument> SvgDocument::parse(std::string_view data) {
    XmlParser parser(data);
    const std::optional<XmlNode> root = parser.parse();
    if (!root.has_value()) {
        return Error{ErrorCode::ParseError, parser.error()};
    }
    Compiler compiler;
    SvgDocument document{compiler.compile(*root)};
    return document;
}

} // namespace jewel
