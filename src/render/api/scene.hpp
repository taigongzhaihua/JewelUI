#pragma once

/// @file
/// @brief 场景快照内部接口：UI 线程向渲染线程传递的帧描述
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/transform.hpp>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <render/api/instance.hpp>
#include <vector>

/// @brief 渲染层：场景项、图集快照与帧快照
namespace jewel::render {

/// @brief 线性 RGBA 颜色
///
/// 后端负责把它编码为交换链的图像格式。
struct ClearColor {
    float r = 0.0f; ///< 红分量，取值 0..1。
    float g = 0.0f; ///< 绿分量，取值 0..1。
    float b = 0.0f; ///< 蓝分量，取值 0..1。
    float a = 1.0f; ///< alpha 分量，取值 0..1。

    friend bool operator==(const ClearColor&, const ClearColor&) = default;
};

/// @brief 画入场景的一个解析形状
///
/// UI 层生成这些条目，渲染线程只把它们转成 GPU 实例，从不访问可视化树。
///
/// 一个条目就是一次绘制操作：带描边的卡片会依次发布填充条目与描边条目，使批次键、
/// 剔除与实例布局保持一致。
struct ShapeItem {
    Shape shape; ///< 形状几何，单位 DIP。
    /// @brief 直通 alpha 画刷
    ///
    /// 画刷为 `Brush::None` 时该条目被剔除。`ShapePaint::Border` 可选带一个纯色
    /// 填充画刷，让边框与填充在同一次覆盖计算中合成，避免圆角抗锯齿边缘叠加两次。
    Brush brush;
    Transform2D transform = Transform2D::identity(); ///< 形状空间到场景空间，单位 DIP。
    float opacity = 1.0f;     ///< 与画刷不透明度相乘，0 会剔除该条目。
    std::optional<Rect> clip; ///< 场景空间中的轴对齐剪裁，按剪刀矩形应用。
    ShapePaint paint = ShapePaint::Fill; ///< 该条目绘制形状的哪个部位。
    /// @brief `ShapePaint::Stroke` 使用的线宽、连接与虚线
    ///
    /// 描边自带画刷，此时上面的 `brush` 不再使用。
    StrokeStyle stroke;
    BorderStyle border; ///< `ShapePaint::Border` 使用的逐边宽度、画刷与虚线。
    ShadowStyle shadow; ///< `ShapePaint::Shadow` 的颜色、过渡半径与偏移。
};

/// @brief 采样图集页面某一区域的定位字形四边形
struct GlyphQuad {
    Rect bounds{}; ///< 字形自身空间中的四边形，通常是 (0, 0, 宽, 高)，单位 DIP。
    Rect uv{};     ///< 页面内的归一化区域。
    Transform2D transform = Transform2D::identity(); ///< 字形空间到场景空间，单位 DIP。
    Color color{1.0f, 1.0f, 1.0f, 1.0f}; ///< 直通 alpha 颜色。
    std::uint32_t layer = 0;             ///< 要采样的数组层，0..3，由图集构建方决定。
};

/// @brief 共用一种图集格式与剪裁矩形的字形集合
///
/// 同一集合内的字形会合批。
struct GlyphItem {
    GlyphFormat format = GlyphFormat::Alpha8; ///< 图集页面格式。
    std::optional<Rect> clip; ///< 场景空间中的轴对齐剪裁，按剪刀矩形应用。
    std::vector<GlyphQuad> glyphs; ///< 按提交顺序排列的字形。
};

/// @brief 一张纹理数组容纳的图集层数
///
/// 生产方必须把 `GlyphQuad::layer` 与 `AtlasPageSnapshot::layer` 保持在该值以下，
/// 超出部分由后端静默丢弃。
inline constexpr std::uint32_t kMaxAtlasLayers = 4;

/// @brief 一张 CPU 图集页的快照
///
/// 后端只在版本号变化时重新上传，静态帧因此只需复制指针。
struct AtlasPageSnapshot {
    std::uint32_t id = 0;     ///< 生产方页面标识，仅用于跟踪已上传版本。
    std::uint32_t layer = 0;  ///< 所在数组层，0..3，由 `GlyphQuad::layer` 选择。
    std::uint32_t width = 0;  ///< 页面宽度，单位像素。
    std::uint32_t height = 0; ///< 页面高度，单位像素。
    GlyphFormat format = GlyphFormat::Alpha8; ///< 页面像素格式。
    std::uint64_t version = 0; ///< 内容版本号，递增即表示像素已更新。
    /// @brief 页面像素，按行紧密排列
    ///
    /// Alpha8 与 Distance 格式每像素 1 字节，Color 格式每像素 4 字节；多个快照
    /// 可以共享同一个缓冲区。
    std::shared_ptr<const std::vector<std::uint8_t>> pixels;
};

/// @brief 由不可变块拼成的条目序列
///
/// 场景每帧重建，但没变过的子树直接沿用上一帧的条目：块共享让拼接退化成指针复制，
/// 条目本身不再搬动。序列的尾部是可变的，供构建期逐条追加。
///
/// @tparam Item 条目类型，如 `ShapeItem` 或 `GlyphItem`。
/// @par 线程安全
/// 只读访问可跨线程；构建期只允许 UI 或渲染线程中的一个写入。
template <typename Item>
class BlockList {
public:
    using Block = std::shared_ptr<const std::vector<Item>>;

    /// @brief 前向迭代器
    ///
    /// 跨块遍历，调用方不需要知道块边界。
    class const_iterator {
    public:
        const_iterator() = default;

        const Item& operator*() const { return *owner_->at(blockIndex_, itemIndex_); }
        const Item* operator->() const { return owner_->at(blockIndex_, itemIndex_); }

        const_iterator& operator++() {
            ++itemIndex_;
            skipEmpty();
            return *this;
        }

        friend bool operator==(const const_iterator& left, const const_iterator& right) {
            return left.blockIndex_ == right.blockIndex_ && left.itemIndex_ == right.itemIndex_;
        }

        friend bool operator!=(const const_iterator& left, const const_iterator& right) {
            return !(left == right);
        }

    private:
        friend class BlockList;
        const_iterator(const BlockList* owner, std::size_t block, std::size_t index)
            : owner_(owner), blockIndex_(block), itemIndex_(index) {}

        void skipEmpty() {
            while (blockIndex_ < owner_->blockCount()) {
                if (itemIndex_ < owner_->blockSize(blockIndex_)) {
                    return;
                }
                ++blockIndex_;
                itemIndex_ = 0;
            }
        }

        const BlockList* owner_ = nullptr;
        std::size_t blockIndex_ = 0;
        std::size_t itemIndex_ = 0;
    };

    /// @brief 预留尾部块的容量
    /// @param[in] count 预计追加的条目数。
    void reserve(std::size_t count) { tail_.reserve(count); }

    /// @brief 为共享块索引预留空间，不扩大首个可变块。
    /// @param[in] count 预计拼接的块数。
    void reserveBlocks(std::size_t count) { blocks_.reserve(count); }

    /// @brief 追加一个条目到尾部块
    /// @param[in] item 条目。
    void push_back(Item item) {
        tail_.push_back(std::move(item));
        ++size_;
    }

    /// @brief 拼接一个不可变块
    ///
    /// 先冻结尾部，拼接因此不会把可变内容夹在块之间。
    /// @param[in] block 要拼接的块；空指针或空块被忽略。
    void appendBlock(Block block) {
        if (block == nullptr || block->empty()) {
            return;
        }
        sealTail();
        blocks_.push_back(std::move(block));
        size_ += blocks_.back()->size();
    }

    /// @brief 冻结尾部块
    /// @return 冻结后的块；尾部为空时返回空指针。
    Block sealTail() {
        if (tail_.empty()) {
            return nullptr;
        }
        auto frozen = std::make_shared<const std::vector<Item>>(std::move(tail_));
        blocks_.push_back(frozen);
        tail_ = std::vector<Item>{};
        return frozen;
    }

    /// @brief 已冻结块的数量
    ///
    /// 冻结块是不可变的，因此它的身份（`shared_ptr`）就是它内容的身份：同一块指针
    /// 在两帧里出现，内容一定逐字节相同。跨帧缓存按块复用结果就依赖这一点。
    /// @return 冻结块数；尾部可变块不计入。
    std::size_t frozenBlockCount() const noexcept { return blocks_.size(); }

    /// @brief 按下标取已冻结块
    /// @param[in] index 块下标，必须小于 `frozenBlockCount()`。
    /// @return 该块的共享指针。
    Block frozenBlock(std::size_t index) const { return blocks_[index]; }

    /// @brief 尾部可变块的只读内容
    /// @return 尾部条目；尾部为空时为空向量。
    const std::vector<Item>& tail() const noexcept { return tail_; }

    /// @brief 尾部块是否可写
    /// @return 尾部至少有一个条目时为 `true`。
    bool tailMutable() const noexcept { return !tail_.empty(); }

    /// @brief 序列中的条目总数
    /// @return 条目数。
    std::size_t size() const noexcept { return size_; }

    /// @brief 序列是否为空
    /// @return 没有任何条目时为 `true`。
    bool empty() const noexcept { return size_ == 0; }

    /// @brief 取最后一个条目
    /// @return 最后一个条目；序列为空时行为未定义。
    const Item& back() const { return tail_.empty() ? blocks_.back()->back() : tail_.back(); }

    /// @brief 取尾部块最后一个条目的可写引用
    /// @pre 尾部非空，见 `tailMutable()`。
    /// @return 可写引用。
    Item& tailBack() { return tail_.back(); }

    /// @brief 按下标读取条目
    ///
    /// 走块查找，供诊断与测试使用；热路径请用迭代器顺序访问。
    /// @param[in] index 条目下标，必须小于 `size()`。
    /// @return 条目引用。
    const Item& operator[](std::size_t index) const {
        for (std::size_t block = 0; block < blockCount(); ++block) {
            const std::size_t count = blockSize(block);
            if (index < count) {
                return *at(block, index);
            }
            index -= count;
        }
        return *at(blockCount() - 1, blockSize(blockCount() - 1) - 1);
    }

    /// @brief 保存从指定位置到末尾的不可变块，只有首块跨越起点时才复制其后缀。
    /// @param[in] first 首个条目的下标。
    /// @param[out] result 按绘制顺序排列的块。
    void freezeSuffix(std::size_t first, std::vector<Block>& result) {
        result.clear();
        if (first >= size_) {
            return;
        }
        sealTail();
        std::size_t begin = blocks_.size();
        std::size_t offset = size_;
        while (offset > first) {
            offset -= blocks_[--begin]->size();
        }
        result.reserve(blocks_.size() - begin);
        if (offset < first) {
            const auto& block = *blocks_[begin++];
            result.push_back(std::make_shared<const std::vector<Item>>(
                block.begin() + static_cast<std::ptrdiff_t>(first - offset), block.end()));
        }
        result.insert(result.end(), blocks_.begin() + static_cast<std::ptrdiff_t>(begin), blocks_.end());
    }

    /// @brief 指向首条目的迭代器
    /// @return 迭代器；空序列时等于 `end()`。
    const_iterator begin() const {
        const_iterator item(this, 0, 0);
        item.skipEmpty();
        return item;
    }

    /// @brief 指向末尾的迭代器
    /// @return 迭代器。
    const_iterator end() const { return const_iterator(this, blockCount(), 0); }

private:
    friend class const_iterator;

    std::size_t blockCount() const noexcept {
        return blocks_.size() + (tail_.empty() ? 0 : 1);
    }

    std::size_t blockSize(std::size_t block) const noexcept {
        return block < blocks_.size() ? blocks_[block]->size() : tail_.size();
    }

    const Item* at(std::size_t block, std::size_t index) const {
        return block < blocks_.size() ? &(*blocks_[block])[index] : &tail_[index];
    }

    std::vector<Block> blocks_;
    std::vector<Item> tail_;
    std::size_t size_ = 0;
};

/// @brief 由 `PaintContext::pushLayer` 产生的一个离屏合成组
///
/// 层可以嵌套：`parent` 指向外层，`kRootLayer` 表示目标本身。`firstItem` 与
/// `itemCount` 按画家顺序圈定该层覆盖的形状条目，后端可以把这一片段渲染到离屏
/// 纹理，再用 `opacity` 与 `blurRadius` 合成。尚未实现层合成的后端可以忽略这个
/// 列表；生产方会保持逐条目透明度的保守取值，使画面仍然正确。
struct SceneLayer {
    /// @brief 顶层组的父层标识
    static constexpr std::uint32_t kRootLayer = 0xFFFFFFFFu;

    std::uint32_t parent = kRootLayer; ///< 外层层的下标，顶层组为 `kRootLayer`。
    float opacity = 1.0f;              ///< 整组不透明度，取值 0..1。
    float blurRadius = 0.0f;           ///< 类高斯模糊半径，单位 DIP，0 表示不模糊。
    /// @brief 背景模糊（模糊画刷）半径，单位 DIP，0 表示不模糊
    ///
    /// 模糊的对象是组之前已经画好的父层内容；组内容随后叠加在模糊后的背景之上。
    float backdropBlurRadius = 0.0f;
    /// @brief 亚克力噪点的不透明度，0 表示不加噪点
    ///
    /// 合成时按设备像素叠加单像素噪点，是 `AcrylicBrush` 材质的一部分。
    float noiseOpacity = 0.0f;
    /// @brief 背景的明度修正，取值 -1..1，0 表示不修正
    ///
    /// 在 tint 之前作用在模糊后的背景上：正数向白色提亮，负数向黑色压暗。
    float luminosity = 0.0f;
    /// @brief 背景的饱和度修正，1 表示不改变，0 表示完全去饱和
    float saturation = 1.0f;
    /// @brief 背景采样越界时的边缘方式（模糊画刷）
    EdgeMode edge = EdgeMode::Clamp;
    std::optional<Rect> clip;          ///< 组打开时生效的场景空间剪刀矩形。
    /// @brief 组打开时生效的裁剪形状（场景空间）
    ///
    /// 条目几何已经与它求交，这里给合成器用来生成形状遮罩：模糊扩散到裁剪几何
    /// 之外的部分由遮罩裁掉。空形状表示直角矩形（剪刀矩形已经精确）。
    Shape clipShape;
    std::uint32_t firstItem = 0;       ///< 该组覆盖的第一个形状条目下标。
    std::uint32_t itemCount = 0;       ///< 该组覆盖的条目数量。
    std::uint32_t firstGlyphRun = 0;   ///< 开组时已有的字形运行数，区分同一形状位置的前后景。
    std::uint32_t glyphRunCount = 0;   ///< 组内字形运行数，含嵌套组。
};

/// @brief 合成器动画通道表
///
/// 在合成器接管属性动画（M6-S6.5）之前保持为空；字段提前存在，是为了让生产方与
/// 渲染线程尽早就帧布局达成一致。
struct AnimationChannelTable {};

/// @brief 渐变查找纹理表
///
/// 在合成器于渲染线程重采样渐变（M6-S6.5）之前保持为空；此前场景构建器把渐变
/// 色标直接烘进形状实例。
struct GradientTable {};

/// @brief 自上一帧以来目标上发生变化的区域
///
/// 用于失效缓存背景与按剪刀矩形清屏。
struct DamageRegion {
    /// @brief 是否需要重新合成整个目标
    ///
    /// 为 `true` 时 `rects` 仅供参考。
    bool entireTarget = true;
    /// @brief 全部受损矩形的并集
    ///
    /// 没有受损内容时为空矩形。
    Rect bounds;
    /// @brief 逐个受损矩形
    ///
    /// 允许用粗略的并集代替精确区域。
    std::vector<Rect> rects;

    /// @brief 加入一个矩形并扩展 `bounds`
    ///
    /// 宽或高非正的矩形被忽略，调用方无需预先过滤。
    /// @param[in] rect 新增的受损矩形，单位 DIP。
    void add(Rect rect) {
        if (!(rect.width > 0.0f) || !(rect.height > 0.0f)) {
            return;
        }
        if (rects.empty()) {
            bounds = rect;
        } else {
            const float left = std::min(bounds.x, rect.x);
            const float top = std::min(bounds.y, rect.y);
            const float right = std::max(bounds.right(), rect.right());
            const float bottom = std::max(bounds.bottom(), rect.bottom());
            bounds = Rect{left, top, right - left, bottom - top};
        }
        rects.push_back(rect);
    }

    /// @brief 重置为“整个目标受损”并清空矩形列表
    void clear() {
        entireTarget = true;
        bounds = Rect{};
        rects.clear();
    }
};

/// @brief 交给渲染线程的不可变逐帧描述
///
/// 层、剪裁栈与受损区域随合成器逐步补齐；快照本身不持有任何 GPU 资源。
struct SceneSnapshot {
    ClearColor clearColor{0.055f, 0.063f, 0.078f, 1.0f}; ///< 清屏颜色。
    /// @brief 视口派生状态的版本号
    ///
    /// 每次缩放、DPI 或主题变化都会递增，后端据此丢弃按旧视口推导出的状态。
    std::uint64_t epoch = 0;
    Size viewport; ///< 目标尺寸，单位 DIP；场景坐标同样使用 DIP。
    /// @brief 构建场景时使用的布局尺寸
    ///
    /// 在布局与呈现解耦（异步缩放，M6-S7.2）之前与 `viewport` 相等。
    Size layoutSize;
    float dpiScale = 1.0f; ///< 每 DIP 的设备像素数，编码器用它换算剪裁与抗锯齿宽度。
    /// @brief 画家顺序的形状条目：后面的条目覆盖前面的条目
    ///
    /// 由不可变块拼成，没变过的子树因此可以整块沿用。
    BlockList<ShapeItem> items;
    std::vector<SceneLayer> layers; ///< 合成组，每组覆盖 `items` 的一段连续区间。
    /// @brief 字形运行
    ///
    /// 字形与形状的先后由 `glyphPositions` 决定；没有位置记录（数组比 `glyphs` 短）的
    /// 运行按过去的规矩排在所有形状之后。
    BlockList<GlyphItem> glyphs;
    /// @brief 每条字形运行的绘制位置：与 `glyphs` 的运行一一对应
    ///
    /// 值是"画在第几个形状条目之后"：0 表示所有形状之前，等于 `items.size()` 表示所有
    /// 形状之后。场景构建期按画笔顺序记录，渲染压平时据此把字形批次插进形状批次之间；
    /// 每个合成组另记字形运行区间，纯背景模糊组即使没有形状也能分隔前后景。
    std::vector<std::uint32_t> glyphPositions;
    /// @brief `glyphs` 引用的图集页面
    ///
    /// 以页面标识关联，同一页面在一帧内只需出现一次。
    std::vector<AtlasPageSnapshot> atlasPages;
    AnimationChannelTable channels; ///< 合成器动画通道，M6-S6.5 前为空。
    GradientTable gradients;        ///< 渐变查找纹理，M6-S6.5 前为空。
    DamageRegion damage;            ///< 自上一帧以来的变化。
};

} // namespace jewel::render
