#pragma once

/// @file
/// @brief 交换链内部接口：可呈现图像队列与尺寸请求
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstdint>
#include <string>

#include <platform/api/window.hpp>

/// @brief 渲染层：交换链与呈现
namespace jewel::render {

/// @brief 创建交换链的参数
struct SwapchainDesc {
    /// @brief 呈现目标窗口，必须比交换链存活更久
    ///
    /// 后端从渲染线程通过该接口创建与销毁原生表面。
    platform::IWindow* window = nullptr;
    std::uint32_t width = 0;  ///< 客户区宽度，单位像素。
    std::uint32_t height = 0; ///< 客户区高度，单位像素。
    bool vsync = true;        ///< 是否与垂直同步对齐呈现。
};

/// @brief 交换链的只读描述信息
struct SwapchainInfo {
    std::uint32_t width = 0;      ///< 当前图像宽度，单位像素。
    std::uint32_t height = 0;     ///< 当前图像高度，单位像素。
    std::uint32_t imageCount = 0; ///< 交换链图像数量。
    bool vsync = true;            ///< 当前是否启用垂直同步。
    std::string format;           ///< 图像格式的可读名称，仅供日志与诊断。
};

/// @brief 一个窗口的可呈现图像队列
///
/// 由渲染线程拥有和使用；UI 线程只通过 `requestResize()` 发布尺寸。
class ISwapchain {
public:
    /// @brief 构造交换链接口
    ISwapchain() = default;

    /// @brief 禁止复制：交换链独占原生资源
    ISwapchain(const ISwapchain&) = delete;

    /// @brief 禁止复制赋值：交换链独占原生资源
    ISwapchain& operator=(const ISwapchain&) = delete;

    /// @brief 销毁交换链及其图像
    virtual ~ISwapchain() = default;

    /// @brief 当前描述信息
    /// @return 描述信息引用，在下次重建前有效。
    virtual const SwapchainInfo& info() const = 0;

    /// @brief 记录新的像素尺寸，在获取下一帧图像前生效
    ///
    /// 连续多次请求只保留最后一次；可从 UI 线程调用。
    /// @param[in] width 新宽度，单位像素。
    /// @param[in] height 新高度，单位像素。
    virtual void requestResize(std::uint32_t width, std::uint32_t height) = 0;

    /// @brief 判断是否有尚未应用的缩放请求
    /// @return 存在待处理请求时为 `true`，即已呈现的图像与窗口尺寸不一致。
    virtual bool isResizePending() const = 0;
};

} // namespace jewel::render
