#pragma once

/// @file
/// @brief 帧编码器内部接口：记录并提交一帧
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/core/result.hpp>
#include <render/api/scene.hpp>
#include <render/api/swapchain.hpp>

/// @brief 渲染层：把场景快照编码为交换链图像
namespace jewel::render {

/// @brief 记录并提交一帧
///
/// 编码器归渲染线程所有；UI 线程只发布 `SceneSnapshot`，绝不调用它的成员。
class IFrameEncoder {
public:
    /// @brief 构造编码器接口
    IFrameEncoder() = default;

    /// @brief 禁止复制：编码器与渲染线程及设备状态绑定
    IFrameEncoder(const IFrameEncoder&) = delete;

    /// @brief 禁止复制赋值：编码器与渲染线程及设备状态绑定
    IFrameEncoder& operator=(const IFrameEncoder&) = delete;

    /// @brief 销毁编码器
    virtual ~IFrameEncoder() = default;

    /// @brief 获取下一张交换链图像、绘制 `scene` 并提交呈现
    ///
    /// 有待处理的缩放请求时先重建交换链；GPU 丢失时返回 `ErrorCode::DeviceLost`。
    /// @param[in,out] target 目标交换链，调用可能触发图像重建。
    /// @param[in] scene 本帧的场景快照，只需在调用期间有效。
    /// @return 失败时返回对应的后端错误。
    virtual jewel::Result<void> encodeFrame(ISwapchain& target,
                                            const SceneSnapshot& scene) = 0;
};

} // namespace jewel::render
