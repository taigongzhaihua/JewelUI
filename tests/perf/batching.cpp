// 批处理与录制的预算检查：先量绘制调用数（批处理的目标），再量每帧录制成本
// （并行录制要压的那一段）。两者必须一起看——批次数太少时，并行录制只是在
// 分发与汇合上白花时间。

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <vector>

#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <render/api/scene_builder.hpp>

#include "support/golden_fixture.hpp"

namespace {

using jewel::BorderStyle;
using jewel::Brush;
using jewel::Color;
using jewel::CornerRadii;
using jewel::EdgeStroke;
using jewel::Rect;
using jewel::Shape;
using jewel::ShadowStyle;
using jewel::SolidBrush;
using jewel::Transform2D;
using jewel::render::BatchKey;
using jewel::render::buildScene;
using jewel::render::BuiltScene;
using jewel::render::DrawKind;
using jewel::render::MaterialKind;
using jewel::render::SceneSnapshot;
using jewel::render::SdfKind;
using jewel::render::ShapeItem;
using jewel::render::ShapePaint;

const Color kSurface = Color::fromHex(0xFFFBFE);
const Color kOutline = Color::fromHex(0x79747E);
const Color kAccent = Color::fromHex(0x6750A4);

// 一张卡片可能发布的三条指令：填充、逐边边框、阴影。`CardShape` 决定发哪几条。
enum class CardShape {
    Fill,        ///< 只有填充：整屏应当合成一个绘制调用。
    FillSmooth,  ///< 只有填充，圆角带平滑（每像素多三次 pow）。
    FillBorder,  ///< 填充 + 边框：两种 `ShapePaint` 交替，逐张卡片拆批。
    Full         ///< 填充 + 边框 + 阴影：三个批次逐张卡片交替。
};

// 卡片列表：`count` 张卡片（8 列 × 25 行刚好铺满 4K），可选逐张卡片各自的裁剪
// 矩形（滚动容器里的行）。
std::vector<ShapeItem> cards(std::size_t count, CardShape shape, bool perCardClip,
                             float width = 440.0f, float height = 78.0f) {
    std::vector<ShapeItem> items;
    items.reserve(count * 3u);
    for (std::size_t index = 0; index < count; ++index) {
        const float column = static_cast<float>(index % 8) * 460.0f;
        const float row = static_cast<float>(index / 8) * 86.0f;
        const Rect bounds{24.0f + column, 24.0f + row, width, height};
        const std::optional<Rect> clip =
            perCardClip ? std::optional<Rect>(bounds) : std::nullopt;

        ShapeItem fill;
        fill.shape = shape == CardShape::FillSmooth
                         ? jewel::rectShape(bounds, CornerRadii::uniform(12.0f),
                                            jewel::CornerSmoothing{0.6f, 0.6f, 0.6f, 0.6f})
                         : jewel::rectShape(bounds, CornerRadii::uniform(12.0f));
        fill.brush = SolidBrush{kSurface};
        fill.clip = clip;
        items.push_back(fill);

        if (shape == CardShape::Fill || shape == CardShape::FillSmooth) {
            continue;
        }
        ShapeItem border;
        border.shape = fill.shape;
        border.paint = ShapePaint::Border;
        border.border = BorderStyle{};
        border.border.top = EdgeStroke{1.0f, SolidBrush{kOutline}};
        border.border.right = border.border.top;
        border.border.bottom = border.border.top;
        border.border.left = border.border.top;
        border.clip = clip;
        items.push_back(border);

        if (shape == CardShape::Full) {
            ShapeItem shadow;
            shadow.shape = fill.shape;
            shadow.paint = ShapePaint::Shadow;
            shadow.brush = SolidBrush{kAccent};
            shadow.shadow = ShadowStyle{Color{0.0f, 0.0f, 0.0f, 0.4f}, 8.0f, {0.0f, 2.0f}};
            shadow.clip = clip;
            items.push_back(shadow);
        }
    }
    return items;
}

// 按绘制部位分组：同一批条目，改成"先所有填充、再所有边框、再所有阴影"。
// 卡片互不重叠，因此分组不改变画面，只改变批次数量。
std::vector<ShapeItem> channelGrouped(const std::vector<ShapeItem>& items) {
    std::vector<ShapeItem> grouped;
    grouped.reserve(items.size());
    const ShapePaint order[3] = {ShapePaint::Shadow, ShapePaint::Fill, ShapePaint::Border};
    for (const ShapePaint paint : order) {
        for (const ShapeItem& item : items) {
            if (item.paint == paint) {
                grouped.push_back(item);
            }
        }
    }
    return grouped;
}

SceneSnapshot sceneOf(std::vector<ShapeItem> items, jewel::Size viewport) {
    SceneSnapshot scene;
    scene.viewport = viewport;
    scene.dpiScale = 1.0f;
    for (ShapeItem& item : items) {
        scene.items.push_back(std::move(item));
    }
    return scene;
}

// 两个相邻批次的键在哪一个字段上分开。用来把"绘制调用多"归因到具体原因，
// 而不是靠猜。
const char* breakReason(const BatchKey& previous, const BatchKey& current) {
    if (previous.kind != current.kind) {
        return "kind";
    }
    if (previous.sdfKind != current.sdfKind) {
        return "sdf";
    }
    if (previous.materialKind != current.materialKind) {
        return "material";
    }
    if (previous.paint != current.paint) {
        return "paint";
    }
    if (previous.layer != current.layer) {
        return "layer";
    }
    if (previous.glyphFormat != current.glyphFormat) {
        return "glyph";
    }
    if (previous.imageSlot != current.imageSlot) {
        return "image";
    }
    if (previous.clipped != current.clipped || previous.left != current.left ||
        previous.top != current.top || previous.right != current.right ||
        previous.bottom != current.bottom) {
        return "clip";
    }
    return "unknown";
}

std::string summarizeBreaks(const BuiltScene& built) {
    std::vector<std::pair<std::string, int>> counts;
    for (std::size_t index = 1; index < built.batches.size(); ++index) {
        const std::string reason = breakReason(built.batches[index - 1].key,
                                               built.batches[index].key);
        auto found = std::find_if(counts.begin(), counts.end(),
                                  [&reason](const auto& entry) { return entry.first == reason; });
        if (found == counts.end()) {
            counts.emplace_back(reason, 1);
        } else {
            ++found->second;
        }
    }
    std::string text;
    for (const auto& [reason, count] : counts) {
        if (!text.empty()) {
            text += ", ";
        }
        text += reason + " " + std::to_string(count);
    }
    return text.empty() ? std::string{"none"} : text;
}

constexpr jewel::Size kFourK{3840.0f, 2160.0f};
constexpr int kPasses = 10;

double milliseconds(std::chrono::steady_clock::duration span) {
    return std::chrono::duration<double, std::milli>(span).count();
}

} // namespace

TEST_CASE("Draw calls follow state changes, not card count", "[perf][batch]") {
    // 200 张卡片（8 列 × 25 行，刚好铺满 4K）：只有填充时整屏一个批次；加上边框与
    // 阴影后逐张交替拆批；逐张卡片不同的裁剪矩形同样拆批。
    constexpr std::size_t kCards = 200;
    const BuiltScene plain = buildScene(sceneOf(cards(kCards, CardShape::Fill, false), kFourK));
    const BuiltScene bordered =
        buildScene(sceneOf(cards(kCards, CardShape::FillBorder, false), kFourK));
    const BuiltScene full = buildScene(sceneOf(cards(kCards, CardShape::Full, false), kFourK));
    const BuiltScene clipped =
        buildScene(sceneOf(cards(kCards, CardShape::Fill, true), kFourK));

    // 断言跟着实际画出的卡片数走，不受剔除影响。
    const std::size_t drawn = plain.stats.drawn;
    REQUIRE(drawn == kCards);
    WARN("draw calls for " << kCards << " cards: fill " << plain.batches.size()
                           << ", fill+border " << bordered.batches.size() << ", full "
                           << full.batches.size() << ", per-card clip "
                           << clipped.batches.size());
    WARN("fill+border breaks: " << summarizeBreaks(bordered) << "; per-card clip breaks: "
                                << summarizeBreaks(clipped));

    CHECK(plain.batches.size() == 1);
    // 边框与填充是两种绘制部位，逐张卡片交替：批次跟着状态切换走。
    CHECK(bordered.batches.size() == 2 * drawn);
    CHECK(full.batches.size() == 3 * drawn);
    // 裁剪矩形逐张卡片不同，同样逐张拆批。
    CHECK(clipped.batches.size() == drawn);
}

TEST_CASE("Recording a frame scales with the draw call count", "[perf][batch]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    // 同一批内容、同样多的着色像素，只有剪切状态不同：一个绘制调用对两百个。
    // 差值除以一百九十九就是每个额外绘制调用的录制开销。
    constexpr std::size_t kCards = 200;
    const auto measure = [&fixture](const SceneSnapshot& scene, std::size_t expectedDraws) {
        jewel::render::OffscreenDesc desc;
        desc.width = static_cast<std::uint32_t>(kFourK.width);
        desc.height = static_cast<std::uint32_t>(kFourK.height);
        auto created = fixture.device->createOffscreenTarget(desc);
        REQUIRE(created.hasValue());
        auto target = std::move(created).value();

        REQUIRE(buildScene(scene).batches.size() == expectedDraws);
        REQUIRE(fixture.device->encodeOffscreen(*target, scene));
        double best = 1e9;
        for (int pass = 0; pass < kPasses; ++pass) {
            const auto start = std::chrono::steady_clock::now();
            REQUIRE(fixture.device->encodeOffscreen(*target, scene));
            const auto end = std::chrono::steady_clock::now();
            best = std::min(best, milliseconds(end - start));
        }
        return best;
    };

    const double one = measure(sceneOf(cards(kCards, CardShape::Fill, false), kFourK), 1);
    const double many = measure(sceneOf(cards(kCards, CardShape::Fill, true), kFourK), kCards);
    // 基线：同样 4K 目标、几乎不着色，剩下的就是清屏、上传与提交等待的固定成本。
    std::vector<ShapeItem> tiny;
    tiny.push_back(cards(1, CardShape::Fill, false).front());
    const double baseline = measure(sceneOf(std::move(tiny), kFourK), 1);
    // 圆角平滑把每像素的距离求值变成三次 pow。
    const double smooth = measure(sceneOf(cards(kCards, CardShape::FillSmooth, false), kFourK), 1);
    // 同样 200 个实例、同样的绘制调用，但覆盖面积只有 1/86：用来把"每个实例的成本"
    // 与"每个像素的成本"分开。
    const double tinyCards = measure(sceneOf(cards(kCards, CardShape::Fill, false, 20.0f, 20.0f),
                                             kFourK),
                                     1);
    // 同一条目集合、同样的着色像素，只差分组方式：两次绘制对四百次，且后者每次
    // 都要切换管线（填充与边框是两种绘制部位）。
    const std::vector<ShapeItem> bordered = cards(kCards, CardShape::FillBorder, false);
    const double grouped = measure(sceneOf(channelGrouped(bordered), kFourK), 2);
    const double interleaved = measure(sceneOf(bordered, kFourK), 2 * kCards);
    const double perSwitch =
        (interleaved - grouped) * 1000.0 / static_cast<double>(2 * kCards - 2);

    WARN("encode 4K: baseline " << baseline * 1000.0 << " us, " << kCards
                                << " cards 1 draw " << one * 1000.0 << " us, " << kCards
                                << " draws " << many * 1000.0 << " us (delta "
                                << (many - one) * 1000.0 << " us)");
    WARN("encode 4K: rounded fill " << one * 1000.0 << " us, smoothed corners "
                                    << smooth * 1000.0 << " us (delta "
                                    << (smooth - one) * 1000.0 << " us), tiny cards "
                                    << tinyCards * 1000.0 << " us (delta "
                                    << (tinyCards - baseline) * 1000.0 << " us over baseline)");
    WARN("encode 4K fill+border: 2 draws " << grouped * 1000.0 << " us, 400 draws "
                                           << interleaved * 1000.0 << " us, " << perSwitch
                                           << " us per extra draw with a pipeline switch");
#if defined(NDEBUG)
    // 两百个绘制调用仍必须在一帧预算内；改变剪切状态不产生可测成本（差值在噪声内），
    // 而"绘制调用 + 切换管线"每个在 1 µs 以下。
    CHECK(many < 8.0);
    CHECK(perSwitch < 1.0);
#endif
}
