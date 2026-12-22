#pragma once

/// @file
/// @brief 渲染线程与交换链管理的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/core/result.hpp>

#include <cstdint>
#include <memory>
#include <render/api/render_device.hpp>
#include <render/api/scene.hpp>
#include <string>
#include <vector>

/// @brief JewelUI 顶层命名空间
namespace jewel {

/// @brief 平台后端抽象层
namespace platform {
/// @brief 平台窗口
class IWindow;
} // namespace platform

/// @brief 渲染服务的内部实现细节
namespace detail {

/// @brief 字形缓存，定义在 `text` 模块
class GlyphCache;

/// @brief 用最新场景替换未呈现的场景，同时保留两次提交的受损范围。
/// @param[in,out] pending 同一表面上尚未消费的快照。
/// @param[in] latest 最新的完整场景。
void coalesceScene(render::SceneSnapshot& pending, render::SceneSnapshot latest);

/// @brief 单个交换链的呈现状态，仅由渲染线程持有。
struct SurfaceFrame {
    render::SceneSnapshot scene; ///< 最近收到的完整内容，缩放时可再次呈现。
    bool pending = false; ///< 此表面是否需要编码。
    bool requireFull = true; ///< 首帧、视口失效或上次编码失败时没有可靠的增量基线。

    /// @brief 接收新的场景，检查它与前一帧的坐标系和背景是否一致。
    /// @param[in] next 当前表面的最新快照。
    void accept(render::SceneSnapshot next);

    /// @brief 用交换链的当前参数生成提交帧，保留原快照供后续比较。
    /// @param[in] color 表面清屏色。
    /// @param[in] size 当前视口大小，单位 DIP。
    /// @param[in] scale 每 DIP 的设备像素数。
    /// @return 可直接交给编码器的场景。
    render::SceneSnapshot prepare(render::ClearColor color, Size size, float scale) const;

    /// @brief 标记该表面需要重新整帧呈现。
    void invalidate() { pending = requireFull = true; }

    /// @brief 完成本次编码；失败后下一次提交必须覆盖整个目标。
    /// @param[in] success 编码是否成功。
    void finish(bool success) {
        pending = false;
        requireFull = !success;
    }
};

/// @brief 分层窗口像素：sRGB 字节空间里的预乘颜色与校准后的 alpha。
struct LayeredWindowPixel {
    std::uint8_t red = 0;   ///< sRGB 字节空间的预乘红通道。
    std::uint8_t green = 0; ///< sRGB 字节空间的预乘绿通道。
    std::uint8_t blue = 0;  ///< sRGB 字节空间的预乘蓝通道。
    std::uint8_t alpha = 0; ///< DWM 按 sRGB 字节空间合成时使用的等效 alpha。
};

/// @brief 把离屏目标读回的线性预乘像素换算为分层窗口像素
///
/// 离屏目标按 sRGB 编码写回 GPU 在线性空间合成的预乘色；DWM 的 `AC_SRC_ALPHA`
/// 却按 sRGB 字节空间合成。只做 alpha 空间预乘仍会把黑色阴影压得过重，浅色浮层的
/// 阴影与圆角边缘因此无法和窗口内直出的结果一致。这里同时校准颜色与 alpha，使 DWM
/// 在纯黑与纯白背景上的合成结果分别等于线性空间合成的对应端点。
/// @param[in] red sRGB 编码的线性预乘红通道值。
/// @param[in] green sRGB 编码的线性预乘绿通道值。
/// @param[in] blue sRGB 编码的线性预乘蓝通道值。
/// @param[in] alpha 该像素的原始 alpha。
/// @return 分层窗口期望的预乘像素。
LayeredWindowPixel layeredWindowPixel(std::uint8_t red,
                                      std::uint8_t green,
                                      std::uint8_t blue,
                                      std::uint8_t alpha);

/// @brief 拥有渲染线程的服务：设备创建、每窗口一条交换链与帧循环
///
/// 方法都从 UI 线程调用；返回值的方法会阻塞到渲染线程应答。
/// @par 线程安全
/// 仅限 UI 线程。
/// @par 生命周期
/// 由创建它的 UI 线程销毁；析构时停止帧循环。
class RenderService {
public:
    /// @brief 构造未启动的服务
    RenderService();

    /// @brief 停止帧循环并销毁服务
    ~RenderService();

    /// @brief 禁止复制：服务独占渲染线程
    RenderService(const RenderService&) = delete;

    /// @brief 禁止复制赋值：服务独占渲染线程
    RenderService& operator=(const RenderService&) = delete;

    /// @brief 启动渲染线程并创建设备
    /// @param[in] desc 设备创建参数。
    /// @return 成功时为空；失败时返回错误且不启动帧循环。
    Result<void> start(const render::DeviceDesc& desc);

    /// @brief 停止帧循环并释放设备
    void stop();

    /// @brief 为窗口创建渲染表面
    /// @param[in] window 目标窗口，必须比表面活得久。
    /// @param[in] width 表面宽度，单位设备像素。
    /// @param[in] height 表面高度，单位设备像素。
    /// @return 成功时为表面标识；失败时返回错误。
    Result<std::uint64_t>
    createSurface(platform::IWindow& window, std::uint32_t width, std::uint32_t height);

    /// @brief 销毁渲染表面
    /// @param[in] surface 表面标识。
    void destroySurface(std::uint64_t surface);

    /// @brief 立即编码一帧并保留为表面的最新帧
    ///
    /// 使窗口首次显示时即带内容；调用会阻塞到渲染线程完成该帧。
    /// @param[in] surface 目标表面。
    /// @param[in] scene 要显示的不可变场景。
    void renderOnce(std::uint64_t surface, const render::SceneSnapshot& scene);

    /// @brief 替换表面保存的场景而不等待新帧
    ///
    /// 同一表面尚未消费的场景只保留最新内容，受损范围合并后再呈现。
    /// @param[in] surface 目标表面。
    /// @param[in] scene 要显示的不可变场景。
    void submitScene(std::uint64_t surface, const render::SceneSnapshot& scene);

    /// @brief 调整表面尺寸
    ///
    /// `width` 与 `height` 单位设备像素；`dpiScale` 用于刷新场景空间，使窗口
    /// 移到其他显示器后 DIP 坐标仍然正确。
    /// @param[in] surface 目标表面。
    /// @param[in] width 新宽度，单位设备像素。
    /// @param[in] height 新高度，单位设备像素。
    /// @param[in] dpiScale 新的 DPI 缩放。
    void
    resizeSurface(std::uint64_t surface, std::uint32_t width, std::uint32_t height, float dpiScale);

    /// @brief 设置表面清屏色
    /// @param[in] surface 目标表面。
    /// @param[in] color 清屏色。
    void setClearColor(std::uint64_t surface, render::ClearColor color);

    /// @brief 渲染适配器的名称
    /// @return 适配器名；首个表面创建设备之前为空。
    std::string deviceName() const;

    /// @brief 后端报告的验证错误数
    /// @return 累计错误数，仅用于诊断与测试。
    std::uint32_t validationErrorCount() const;

    /// @brief 全进程共用的字形图集
    ///
    /// 设备端的图集纹理与页账本只有一份（页号全局记账、图层数固定），页的分配因此也只能
    /// 有一份：每个窗口各建一个缓存会让两边页号与图层互相覆盖，画面上就是"一开第二个
    /// 窗口，第一个窗口的字就乱"。窗口从这里取同一份缓存。
    /// @return 字形缓存引用；服务存活期间有效。
    GlyphCache& glyphs();

    /// @brief 建一块逐像素透明的浮层表面
    ///
    /// 分层窗口没有交换链：渲染线程把它画进离屏目标，再把像素读回内存交给系统合成。适合
    /// 提示条、菜单这类小面积浮层——面积越大，读回与合成的代价越高。
    /// @param[in] width 宽度，单位设备像素。
    /// @param[in] height 高度，单位设备像素。
    /// @param[in] dpiScale 每 DIP 的设备像素数。
    /// @return 浮层句柄；失败时返回错误。
    Result<std::uint64_t> createLayer(std::uint32_t width,
                                      std::uint32_t height,
                                      float dpiScale);
    /// @brief 销毁浮层表面
    /// @param[in] layer 浮层句柄。
    void destroyLayer(std::uint64_t layer);
    /// @brief 渲染浮层并取回像素
    ///
    /// 返回 32 位**预乘** BGRA、首行在上、逐行紧密排列，尺寸与建层时一致。同步等待渲染
    /// 线程完成——浮层是静态的小块内容，等一帧比引入第二套异步管线省事得多。
    /// @param[in] layer 浮层句柄。
    /// @param[in] scene 要渲染的场景。
    /// @return 预乘 BGRA 像素；失败时返回错误。
    Result<std::vector<std::uint8_t>>
    renderLayer(std::uint64_t layer, const render::SceneSnapshot& scene);

private:
    /// @brief 渲染线程实现，定义在 `render_service.cpp`
    class Impl;
    std::unique_ptr<Impl> impl_; ///< 实现指针，构造时创建。
};

} // namespace detail
} // namespace jewel
