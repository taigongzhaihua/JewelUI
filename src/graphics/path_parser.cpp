#include <jewel/graphics/path_shape.hpp>

#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>

namespace jewel {

namespace {

// SVG/WPF 路径迷你语言的读取器：跳过分隔符、读命令字母、读数与弧标志。
class Reader {
public:
    explicit Reader(std::string_view data) noexcept : data_(data) {}

    bool atEnd() noexcept {
        skipSeparators();
        return index_ >= data_.size();
    }

    char peek() noexcept {
        skipSeparators();
        return index_ < data_.size() ? data_[index_] : '\0';
    }

    void advance() noexcept {
        if (index_ < data_.size()) {
            ++index_;
        }
    }

    std::size_t offset() const noexcept { return index_; }

    bool readNumber(float& out) noexcept {
        skipSeparators();
        if (index_ >= data_.size()) {
            return false;
        }
        // `from_chars` 的浮点语法不含前导 '+'，而 SVG 允许。
        if (data_[index_] == '+') {
            ++index_;
        }
        const char* first = data_.data() + index_;
        const char* last = data_.data() + data_.size();
        float value = 0.0f;
        const std::from_chars_result result =
            std::from_chars(first, last, value, std::chars_format::general);
        if (result.ec != std::errc{} || result.ptr == first) {
            return false;
        }
        index_ = static_cast<std::size_t>(result.ptr - data_.data());
        out = value;
        return true;
    }

    // 弧的大弧/方向标志是单个字符，可以紧挨着写（`01`）。
    bool readFlag(bool& out) noexcept {
        skipSeparators();
        if (index_ >= data_.size()) {
            return false;
        }
        const char value = data_[index_];
        if (value != '0' && value != '1') {
            return false;
        }
        ++index_;
        out = value == '1';
        return true;
    }

private:
    void skipSeparators() noexcept {
        while (index_ < data_.size()) {
            const char value = data_[index_];
            const bool separator = value == ' ' || value == '\t' || value == '\r' ||
                                   value == '\n' || value == ',' || value == '\f' ||
                                   value == '\v';
            if (!separator) {
                break;
            }
            ++index_;
        }
    }

    std::string_view data_;
    std::size_t index_ = 0;
};

bool isCommand(char value) noexcept {
    switch (value) {
    case 'M':
    case 'm':
    case 'L':
    case 'l':
    case 'H':
    case 'h':
    case 'V':
    case 'v':
    case 'C':
    case 'c':
    case 'S':
    case 's':
    case 'Q':
    case 'q':
    case 'T':
    case 't':
    case 'A':
    case 'a':
    case 'Z':
    case 'z':
        return true;
    default:
        return false;
    }
}

Error syntaxError(std::size_t offset, std::string_view detail) {
    return Error{ErrorCode::ParseError,
                 "path data: " + std::string(detail) + " at offset " + std::to_string(offset)};
}

Point reflect(Point control, Point current) noexcept {
    return Point{2.0f * current.x - control.x, 2.0f * current.y - control.y};
}

// 正在累积的图形：第一条命令开启它，之后的线段依次追加。
struct FigureBuilder {
    PathShape* geometry = nullptr;
    PathFigure figure;
    bool active = false;

    void begin(Point start) {
        flush();
        figure = PathFigure{};
        figure.startPoint = start;
        active = true;
    }

    void add(PathSegment segment) { figure.segments.push_back(std::move(segment)); }

    void close() {
        if (active) {
            figure.isClosed = true;
            flush();
        }
    }

    void flush() {
        if (active) {
            geometry->figures.push_back(std::move(figure));
            figure = PathFigure{};
            active = false;
        }
    }
};

} // namespace

Result<PathShape> PathShape::parse(std::string_view data) {
    Reader reader(data);
    PathShape geometry;
    FigureBuilder builder;
    builder.geometry = &geometry;

    Point current{};
    Point lastCubic{};
    Point lastQuadratic{};
    char previous = '\0';

    while (!reader.atEnd()) {
        const std::size_t commandOffset = reader.offset();
        const char raw = reader.peek();
        if (!isCommand(raw)) {
            return syntaxError(commandOffset, "unexpected character");
        }
        reader.advance();
        const char letter = static_cast<char>(std::toupper(raw));
        const bool relative = std::islower(static_cast<unsigned char>(raw)) != 0;

        if (letter == 'Z') {
            builder.close();
            // `Z` 之后当前点回到子路径起点，后续命令从这里开新图形（与 SVG 一致）。
            if (!geometry.figures.empty()) {
                current = geometry.figures.back().startPoint;
            }
            previous = 'Z';
            continue;
        }

        // 与 WPF/SVG 一致：路径数据必须以 moveto 开头；`Z` 之后隐式开新图形。
        if (letter != 'M' && !builder.active) {
            if (geometry.figures.empty()) {
                return syntaxError(commandOffset, "path data must start with a moveto");
            }
            builder.begin(current);
        }

        bool first = true;
        while (true) {
            const char next = reader.peek();
            if (next == '\0' || isCommand(next)) {
                if (first) {
                    return syntaxError(reader.offset(), "command needs parameters");
                }
                break;
            }
            float values[7] = {};
            int count = 0;
            switch (letter) {
            case 'M':
            case 'L':
            case 'T':
                count = 2;
                break;
            case 'H':
            case 'V':
                count = 1;
                break;
            case 'S':
            case 'Q':
                count = 4;
                break;
            case 'C':
                count = 6;
                break;
            case 'A':
                count = 7;
                break;
            default:
                return syntaxError(commandOffset, "unsupported command");
            }
            for (int index = 0; index < count; ++index) {
                if (letter == 'A' && (index == 3 || index == 4)) {
                    bool flag = false;
                    if (!reader.readFlag(flag)) {
                        return syntaxError(reader.offset(), "expected an arc flag");
                    }
                    values[index] = flag ? 1.0f : 0.0f;
                    continue;
                }
                if (!reader.readNumber(values[index])) {
                    return syntaxError(reader.offset(), "expected a number");
                }
            }

            const auto absolute = [relative, &current](float x, float y) {
                return relative ? Point{current.x + x, current.y + y} : Point{x, y};
            };

            switch (letter) {
            case 'M': {
                const Point point = absolute(values[0], values[1]);
                if (first) {
                    builder.begin(point);
                } else {
                    // `M` 之后重复出现的坐标对按直线处理（SVG 语义）。
                    builder.add(LineSegment{point});
                }
                current = point;
                previous = 'M';
                break;
            }
            case 'L': {
                const Point point = absolute(values[0], values[1]);
                builder.add(LineSegment{point});
                current = point;
                previous = 'L';
                break;
            }
            case 'H': {
                const float x = relative ? current.x + values[0] : values[0];
                builder.add(LineSegment{Point{x, current.y}});
                current = Point{x, current.y};
                previous = 'H';
                break;
            }
            case 'V': {
                const float y = relative ? current.y + values[0] : values[0];
                builder.add(LineSegment{Point{current.x, y}});
                current = Point{current.x, y};
                previous = 'V';
                break;
            }
            case 'C': {
                const Point control1 = absolute(values[0], values[1]);
                const Point control2 = absolute(values[2], values[3]);
                const Point point = absolute(values[4], values[5]);
                builder.add(BezierSegment{control1, control2, point});
                current = point;
                lastCubic = control2;
                previous = 'C';
                break;
            }
            case 'S': {
                const Point control1 = (previous == 'C' || previous == 'S')
                                           ? reflect(lastCubic, current)
                                           : current;
                const Point control2 = absolute(values[0], values[1]);
                const Point point = absolute(values[2], values[3]);
                builder.add(BezierSegment{control1, control2, point});
                current = point;
                lastCubic = control2;
                previous = 'S';
                break;
            }
            case 'Q': {
                const Point control = absolute(values[0], values[1]);
                const Point point = absolute(values[2], values[3]);
                builder.add(QuadraticBezierSegment{control, point});
                current = point;
                lastQuadratic = control;
                previous = 'Q';
                break;
            }
            case 'T': {
                const Point control = (previous == 'Q' || previous == 'T')
                                          ? reflect(lastQuadratic, current)
                                          : current;
                const Point point = absolute(values[0], values[1]);
                builder.add(QuadraticBezierSegment{control, point});
                current = point;
                lastQuadratic = control;
                previous = 'T';
                break;
            }
            case 'A': {
                const Point point = absolute(values[5], values[6]);
                builder.add(ArcSegment{point, Size{values[0], values[1]}, values[2],
                                       values[3] != 0.0f,
                                       values[4] != 0.0f ? SweepDirection::Clockwise
                                                         : SweepDirection::Counterclockwise});
                current = point;
                previous = 'A';
                break;
            }
            default:
                return syntaxError(commandOffset, "unsupported command");
            }
            first = false;
        }
    }
    builder.flush();
    return geometry;
}

} // namespace jewel
