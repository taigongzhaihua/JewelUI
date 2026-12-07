#pragma once

/// @file
/// @brief 渲染设备内部接口：后端选择、设备描述与离屏目标
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstdint>
#include <memory>
#include <span>
#include <string>

#include <jewel/core/result.hpp>
#include <render/api/frame_encoder.hpp>

/// @brief 渲染层：渲染设备与离屏目标
namespace jewel::render {

// 调试构建在设置了 JEWEL_ENABLE_VULKAN_VALIDATION 时默认开启校验层；
// 发布构建仍可通过 `DeviceDesc` 选择开启。
#if defined(JEWEL_RENDER_VALIDATION_DEFAULT) && JEWEL_RENDER_VALIDATION_DEFAULT
/// @brief 默认是否启用后端校验层
inline constexpr bool kDefaultValidation = true;
#else
/// @brief 默认是否启用后端校验层
inline constexpr bool kDefaultValidation = false;
#endif

/// @brief 创建渲染设备的参数
struct DeviceDesc {
    std::string applicationName = "JewelUI"; ///< 传给驱动的应用名，用于诊断。
    bool enableValidation = kDefaultValidation; ///< 是否启用校验层。
    /// @brief 偏好的设备名子串
    ///
    /// 与适配器名做子串匹配；为空时完全由后端评分决定。
    std::string preferredDevice;
};

/// @brief 已选物理设备的只读信息
struct DeviceInfo {
    std::string name;                ///< 适配器名称。
    std::string driverName;          ///< 驱动名称。
    std::uint32_t apiVersion = 0;    ///< API 版本，采用 `VK_MAKE_VERSION` 布局。
    std::uint32_t driverVersion = 0; ///< 驱动版本，编码由厂商定义。
    std::uint32_t vendorId = 0;      ///< 厂商 ID。
    std::uint32_t deviceId = 0;      ///< 设备 ID。
    bool discrete = false;           ///< 是否为独立显卡。
};

/// @brief 离屏颜色目标的参数
///
/// 目前用于黄金图像测试，之后用于合成层与背景效果。
struct OffscreenDesc {
    std::uint32_t width = 0;  ///< 目标宽度，单位像素。
    std::uint32_t height = 0; ///< 目标高度，单位像素。
};

/// @brief 离屏颜色目标
///
/// 由 `IRenderDevice::createOffscreenTarget()` 创建，归渲染线程所有。
class IOffscreenTarget {
public:
    /// @brief 构造离屏目标接口
    IOffscreenTarget() = default;

    /// @brief 禁止复制：目标独占 GPU 图像
    IOffscreenTarget(const IOffscreenTarget&) = delete;

    /// @brief 禁止复制赋值：目标独占 GPU 图像
    IOffscreenTarget& operator=(const IOffscreenTarget&) = delete;

    /// @brief 销毁离屏目标及其图像
    virtual ~IOffscreenTarget() = default;

    /// @brief 目标宽度
    /// @return 宽度，单位像素。
    virtual std::uint32_t width() const = 0;

    /// @brief 目标高度
    /// @return 高度，单位像素。
    virtual std::uint32_t height() const = 0;

    /// @brief 把已渲染的像素读回内存
    ///
    /// 像素为紧密排列的 RGBA8、sRGB 编码、首行在上。
    /// @param[out] destination 目标缓冲，必须能容纳 `width() * height() * 4` 字节。
    /// @return 失败时返回后端错误；缓冲不足属于调用方错误。
    virtual Result<void> readPixels(std::span<std::uint8_t> destination) = 0;
};

/// @brief 图形后端
///
/// 所有方法都在调用 `initialize()` 的渲染线程上执行，UI 线程不得访问；其他线程
/// 只能通过交换链的尺寸请求与场景快照交互。
class IRenderDevice : public IFrameEncoder {
public:
    /// @brief 构造渲染设备接口
    IRenderDevice() = default;

    /// @brief 禁止复制：设备独占 GPU 资源
    IRenderDevice(const IRenderDevice&) = delete;

    /// @brief 禁止复制赋值：设备独占 GPU 资源
    IRenderDevice& operator=(const IRenderDevice&) = delete;

    /// @brief 销毁设备并释放后端资源
    ~IRenderDevice() override = default;

    /// @brief 创建实例并完成设备选择
    ///
    /// 记录调用线程为渲染线程；之后的设备级调用都会校验线程。
    /// @param[in] desc 设备描述。
    /// @return 失败时返回后端错误，设备保持未初始化。
    virtual Result<void> initialize(const DeviceDesc& desc) = 0;

    /// @brief 释放全部后端资源并回到未初始化状态
    virtual void shutdown() = 0;

    /// @brief 已选设备的信息
    ///
    /// 物理设备的选择需要表面来测试呈现支持，因此在首个交换链存在后才有意义。
    /// @return 设备信息引用，在 `shutdown()` 前有效。
    virtual const DeviceInfo& info() const = 0;

    /// @brief 设备是否已丢失
    ///
    /// 驱动报告 `VK_ERROR_DEVICE_LOST` 后置位；恢复方式是 `shutdown()` 后重新
    /// `initialize()` 并重建交换链。
    /// @return 已丢失时为 `true`。
    virtual bool isDeviceLost() const = 0;

    /// @brief 为窗口创建交换链
    /// @param[in] desc 交换链描述。
    /// @return 新交换链；失败时返回后端错误。
    virtual Result<std::unique_ptr<ISwapchain>> createSwapchain(const SwapchainDesc& desc) = 0;

    /// @brief 创建离屏颜色目标
    ///
    /// 设备在首个交换链出现时才真正创建，因为选择物理设备需要表面。
    /// @param[in] desc 目标描述。
    /// @return 新目标；失败时返回后端错误。
    virtual Result<std::unique_ptr<IOffscreenTarget>> createOffscreenTarget(
        const OffscreenDesc& desc) = 0;

    /// @brief 把 `scene` 渲染到 `target` 并等待 GPU 完成
    ///
    /// 返回后即可读回像素，因此每次调用都有一次同步等待。
    /// @param[in,out] target 离屏目标，尺寸必须与快照视口一致。
    /// @param[in] scene 本帧的场景快照。
    /// @return 失败时返回后端错误。
    virtual Result<void> encodeOffscreen(IOffscreenTarget& target,
                                        const SceneSnapshot& scene) = 0;

    /// @brief 最近一帧重画了多少
    ///
    /// 增量重绘的验证与剖析都要用它：整屏重绘与"只更新脏区"在像素上一样，只有这里
    /// 能区分。
    struct FramePass {
        bool partial = false; ///< 为真时没有整屏重绘（可能只画了脏区，也可能没画）。
        std::uint32_t passes = 0; ///< 这一帧画了几趟：整屏 1 趟，分散脏区按矩形各一趟。
        /// 实际重画的区域，单位 DIP：整屏重绘时是整幅视口，什么都没画时为空。
        Rect damage{};
    };

    /// @brief 最近一帧重画了多少
    /// @return 最近一帧（含离屏与交换链渲染）的绘制范围。
    virtual FramePass lastPass() const = 0;

    /// @brief 自 `initialize()` 以来后端报告的校验错误数
    ///
    /// 仅用于诊断；没有校验层的后端恒为 0。
    /// @return 校验错误数量。
    virtual std::uint32_t validationErrorCount() const = 0;

    /// @brief 等待 GPU 完成已提交的全部工作
    /// @return 失败时返回后端错误。
    virtual Result<void> waitIdle() = 0;
};

/// @brief 创建 `JEWEL_RENDERER` 选定的渲染后端
/// @return 新的渲染设备；后端不受支持时返回 `nullptr`。
std::unique_ptr<IRenderDevice> createRenderDevice();

} // namespace jewel::render
