#pragma once

/// @file
/// @brief 绘制记录状态与录制访问入口的内部接口。
///
/// 绘制上下文、显示列表与场景构建器共享这些类型；控件看不到本文件，由框架
/// 驱动变换栈、播放子显示列表并把记录转换为场景。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/paint_context.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/// @brief JewelUI 顶层命名空间
namespace jewel {

/// @brief 控件树中的运行时对象，定义在公开的 `ui` 模块
class Widget;

} // namespace jewel

/// @brief 绘制记录的内部实现细节
namespace jewel::detail {

/// @brief `DisplayList` 背后的不可变载荷
struct DisplayListData {
    std::vector<PaintCommand> commands; ///< 绘制指令，按记录顺序。
    DisplayListKey key; ///< 显示列表的缓存键。
    Rect damage{}; ///< 本次记录触及的区域，单位 DIP。
    std::size_t drawCount = 0; ///< 实际绘制指令数，默认 0。
    std::size_t maxClipDepth = 0; ///< 达到过的最大裁剪深度，默认 0。
    std::size_t maxLayerDepth = 0; ///< 达到过的最大图层深度，默认 0。
};

/// @brief `PaintContext` 的记录目标
///
/// 定义在公开头文件之外，使容器成员与块簿记保持在 UI 模块内部；一次录制作业
/// 创建一个实例，录制结束后转换为 `DisplayListData`。
struct PaintRecorder {
    Size targetSize{}; ///< 目标的逻辑尺寸，单位 DIP。
    float dpiScale = 1.0f; ///< DPI 缩放，默认 1。
    DisplayListKey key; ///< 将要生成的显示列表键。

    std::vector<PaintCommand> commands; ///< 已记录的绘制指令。
    std::vector<Transform2D> transforms{Transform2D::identity()}; ///< 变换栈，栈顶供绘制使用。
    std::vector<Rect> clips; ///< 每个未关闭裁剪的包围盒，按记录空间表示。
    std::vector<PaintCommandKind> blocks; ///< 按压栈顺序排列的未关闭块。
    std::size_t maxClipDepth = 0; ///< 达到过的最大裁剪深度。
    std::size_t maxLayerDepth = 0; ///< 达到过的最大图层深度。

    Rect damage{}; ///< 累积的脏区，单位 DIP。
    bool hasDamage = false; ///< `damage` 是否已设置，默认 `false`。
    /// @brief 是否累计脏区
    ///
    /// 脏区只在增量重绘时需要，而每条指令都要为此做一次几何变换；不需要时关掉，
    /// 逐帧重录显示列表就不会付这笔钱。
    bool trackDamage = true;

    /// @brief 当前绘制变换
    /// @return 变换栈顶的变换。
    Transform2D transform() const noexcept { return transforms.back(); }

    /// @brief 当前可见范围
    ///
    /// 没有开启裁剪时返回整个目标矩形。
    /// @return 可见区域，单位 DIP。
    Rect clipBounds() const noexcept {
        if (clips.empty()) {
            return Rect{0.0f, 0.0f, targetSize.width, targetSize.height};
        }
        return clips.back();
    }

    /// @brief 当前裁剪深度
    ///
    /// `clips` 只在压入裁剪时增长，因此其大小等于裁剪深度，其余未关闭块是
    /// 图层。
    /// @return 未关闭的裁剪数量。
    std::size_t clipDepth() const noexcept { return clips.size(); }

    /// @brief 当前图层深度
    /// @return 未关闭的图层数量。
    std::size_t layerDepth() const noexcept { return blocks.size() - clips.size(); }

    /// @brief 把一块区域并入脏区
    ///
    /// 区域先与当前可见范围求交；求交后为空时忽略。
    /// @param[in] rect 新增脏区，单位 DIP。
    void addDamage(Rect rect) {
        rect = rect.intersected(clipBounds());
        if (rect.isEmpty()) {
            return;
        }
        damage = hasDamage ? damage.united(rect) : rect;
        hasDamage = true;
    }
};

/// @brief 仅限框架使用的绘制钩子
///
/// 控件只通过公开绘制入口记录；绘制遍历用这些钩子放置控件的显示列表，并
/// 应用每个视觉的渲染变换。
/// @par 线程安全
/// 仅限 UI 线程。
/// @par 生命周期
/// 传入的 `DisplayList` 必须在调用期间保持存活。
class PaintVisitor {
public:
    /// @brief 销毁接收者
    virtual ~PaintVisitor() = default;

    /// @brief 压入一层变换
    /// @param[in] localToParent 本控件相对父级的变换。
    virtual void pushTransform(const Transform2D& localToParent) = 0;

    /// @brief 弹出最近压入的变换
    virtual void popTransform() = 0;

    /// @brief 压入一层裁剪
    /// @param[in] shape 裁剪形状，位于记录空间。
    /// @param[in] scissorOnly 为真时形状只提供包围盒。
    virtual void pushClip(const Shape& shape, bool scissorOnly) = 0;

    /// @brief 弹出最近压入的裁剪
    virtual void popClip() = 0;

    /// @brief 打开一个合成组
    /// @param[in] opacity 组不透明度。
    /// @param[in] blurRadius 组内容模糊半径，单位 DIP。
    virtual void pushLayer(float opacity, float blurRadius) = 0;

    /// @brief 关闭最近的合成组
    virtual void popLayer() = 0;

    /// @brief 播放一个控件的显示列表
    /// @param[in] list 该控件自身的绘制指令，位于控件局部空间。
    virtual void play(const DisplayList& list) = 0;

    /// @brief 尝试整段复用或剔除一棵子树
    ///
    /// 遍历在访问该控件的显示列表与子控件之前调用；返回 `true` 表示接收者已经把
    /// 整棵子树的绘制内容并进场景，或确认其完全被裁剪，遍历不再深入。
    /// @param[in] widget 即将绘制的控件。
    /// @return 已整段处理时为 `true`。
    virtual bool reuseSubtree(Widget& widget) { (void)widget; return false; }

    /// @brief 一段子树的绘制内容开始
    /// @param[in] widget 该子树的根控件。
    virtual void beginSubtree(Widget& widget) { (void)widget; }

    /// @brief 一段子树的绘制内容结束
    ///
    /// 接收者可以在这里把刚产出的条目记成可复用片段。
    /// @param[in] widget 该子树的根控件。
    virtual void endSubtree(Widget& widget) { (void)widget; }
};

/// @brief 把 `PaintContext` 当接收者用的适配器
///
/// 走它时遍历的产物是一份扁平显示列表，与直接解释控件树完全等价。
/// @par 线程安全
/// 仅限 UI 线程。
class PaintContextVisitor final : public PaintVisitor {
public:
    /// @brief 绑定目标上下文
    /// @param[in,out] context 接收绘制指令的上下文。
    explicit PaintContextVisitor(PaintContext& context) : context_(context) {}

    void pushTransform(const Transform2D& localToParent) override;
    void popTransform() override;
    void pushClip(const Shape& shape, bool scissorOnly) override;
    void popClip() override;
    void pushLayer(float opacity, float blurRadius) override;
    void popLayer() override;
    void play(const DisplayList& list) override;

private:
    PaintContext& context_;
};

/// @brief 仅限框架使用的绘制钩子
///
/// 控件只通过公开绘制入口记录；绘制遍历用这些钩子放置控件的显示列表，并
/// 应用每个视觉的渲染变换。
/// @par 线程安全
/// 仅限 UI 线程。
/// @par 生命周期
/// 传入的 `DisplayList` 必须在调用期间保持存活。
class PaintAccess {
public:
    /// @brief 在独立绘制回调之间逆序闭合未结束的裁剪和图层。
    /// @param[in,out] context 目标绘制上下文。
    static void closeBlocks(PaintContext& context);

    /// @brief 压入一层变换
    /// @param[in,out] context 目标绘制上下文。
    /// @param[in] transform 要压入的变换。
    static void pushTransform(PaintContext& context, const Transform2D& transform);

    /// @brief 弹出最近压入的变换
    /// @pre 栈内至少有一层，栈底的恒等变换不会被弹出。
    /// @param[in,out] context 目标绘制上下文。
    static void popTransform(PaintContext& context);

    /// @brief 把一条显示列表播放进上下文
    ///
    /// 播放时把 `transform` 与组不透明度 `opacity` 合成到记录中；列表自身的
    /// 裁剪与图层在播放块内保持配平。
    /// @param[in,out] context 目标绘制上下文。
    /// @param[in] list 要播放的显示列表。
    /// @param[in] transform 播放前叠加的变换。
    /// @param[in] opacity 合成的不透明度，取值范围 0 到 1，默认 1。
    static void play(PaintContext& context,
                     const DisplayList& list,
                     const Transform2D& transform,
                     float opacity = 1.0f);

    /// @brief 开启或关闭脏区累计
    ///
    /// 只有增量重绘需要脏区；关掉之后录制不再为每条指令做几何变换。
    /// @param[in,out] context 目标绘制上下文。
    /// @param[in] track 是否累计脏区。
    static void setDamageTracking(PaintContext& context, bool track);

    /// @brief 一条绘制指令可能触及的矩形
    ///
    /// 描边、边框与阴影会向外扩张；裁剪与图层标记返回空矩形。坐标位于指令自身
    /// 的记录空间，调用方负责换算与求交。
    /// @param[in] command 绘制指令。
    /// @return 保守的包围矩形；不绘制任何内容时为空矩形。
    static Rect commandBounds(const PaintCommand& command);

    /// @brief 预留指令容量
    ///
    /// 记录器按需增长，而一条指令要搬动形状、画刷与样式；逐帧重录一棵大树时这些
    /// 重搬是主要开销。调用方知道总量（见 `paintCommandEstimate`）时先预留，
    /// 录制就只剩一次分配。
    /// @param[in,out] context 目标绘制上下文。
    /// @param[in] commands 预计的指令数（含裁剪与图层标记）。
    static void reserve(PaintContext& context, std::size_t commands);
};

} // namespace jewel::detail
