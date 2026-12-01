#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>

#include <jewel/core/result.hpp>
#include <render/api/frame_encoder.hpp>

namespace jewel::render {

/// Validation defaults to on in debug builds when JEWEL_ENABLE_VULKAN_VALIDATION
/// is set; a release build can still opt in through DeviceDesc.
#if defined(JEWEL_RENDER_VALIDATION_DEFAULT) && JEWEL_RENDER_VALIDATION_DEFAULT
inline constexpr bool kDefaultValidation = true;
#else
inline constexpr bool kDefaultValidation = false;
#endif

struct DeviceDesc {
    std::string applicationName = "JewelUI";
    bool enableValidation = kDefaultValidation;
    /// Substring matched against the adapter name; empty lets the score decide.
    std::string preferredDevice;
};

struct DeviceInfo {
    std::string name;
    std::string driverName;
    std::uint32_t apiVersion = 0;    // VK_MAKE_VERSION layout
    std::uint32_t driverVersion = 0; // vendor specific
    std::uint32_t vendorId = 0;
    std::uint32_t deviceId = 0;
    bool discrete = false;
};

/// Off-screen colour target, used for golden image tests today and for
/// compositor layers and background effects later.
struct OffscreenDesc {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

class IOffscreenTarget {
public:
    IOffscreenTarget() = default;
    IOffscreenTarget(const IOffscreenTarget&) = delete;
    IOffscreenTarget& operator=(const IOffscreenTarget&) = delete;
    virtual ~IOffscreenTarget() = default;

    virtual std::uint32_t width() const = 0;
    virtual std::uint32_t height() const = 0;

    /// Copies the rendered pixels back as tightly packed RGBA8, sRGB encoded,
    /// top row first. `destination` must hold width() * height() * 4 bytes.
    virtual Result<void> readPixels(std::span<std::uint8_t> destination) = 0;
};

/// Graphics backend. Every method runs on the render thread that called
/// initialize(); the UI thread must not touch it.
class IRenderDevice : public IFrameEncoder {
public:
    IRenderDevice() = default;
    IRenderDevice(const IRenderDevice&) = delete;
    IRenderDevice& operator=(const IRenderDevice&) = delete;
    ~IRenderDevice() override = default;

    virtual Result<void> initialize(const DeviceDesc& desc) = 0;
    virtual void shutdown() = 0;

    /// Valid after the first swapchain exists: selecting a physical device needs
    /// a surface to test presentation support against.
    virtual const DeviceInfo& info() const = 0;

    /// Set once the driver reported VK_ERROR_DEVICE_LOST. Recovery is
    /// shutdown() followed by initialize() and new swapchains.
    virtual bool isDeviceLost() const = 0;

    virtual Result<std::unique_ptr<ISwapchain>> createSwapchain(const SwapchainDesc& desc) = 0;

    /// Creates an off-screen colour target. The device itself is created lazily
    /// on the first swapchain, because choosing a physical device needs a surface.
    virtual Result<std::unique_ptr<IOffscreenTarget>> createOffscreenTarget(
        const OffscreenDesc& desc) = 0;

    /// Renders `scene` into `target` and waits for the GPU to finish, so the
    /// pixels can be read back immediately.
    virtual Result<void> encodeOffscreen(IOffscreenTarget& target,
                                        const SceneSnapshot& scene) = 0;

    /// Diagnostics: backend-reported validation errors since initialize().
    /// Backends without a validation layer always report 0.
    virtual std::uint32_t validationErrorCount() const = 0;

    virtual Result<void> waitIdle() = 0;
};

/// Creates the backend selected by JEWEL_RENDERER.
std::unique_ptr<IRenderDevice> createRenderDevice();

} // namespace jewel::render
