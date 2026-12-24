#pragma once

/// @file
/// @brief Vulkan 后端的共享内部类型、加载器与设备接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#if !defined(WIN32_LEAN_AND_MEAN)
#define WIN32_LEAN_AND_MEAN
#endif
#if !defined(NOMINMAX)
#define NOMINMAX
#endif

#include <windows.h>

#include <vulkan/vulkan.h>

#include <array>
#include <compare>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <jewel/core/result.hpp>
#include <jewel/graphics/bitmap.hpp>
#include <render/api/instance.hpp>
#include <render/api/render_device.hpp>
#include <render/api/scene_builder.hpp>
#include <render/api/swapchain.hpp>

namespace jewel::render::vulkan {

using jewel::Error;
using jewel::ErrorCode;
using jewel::Result;

/// Frames the CPU may run ahead of the GPU.
inline constexpr std::uint32_t kFramesInFlight = 3;

/// Every entry point the backend uses, resolved from vulkan-1.dll at run time so
/// no import library (and no SDK) is required to link or to run.
#define JEWEL_VULKAN_FUNCTIONS(X)                                                                  \
    X(vkCreateInstance)                                                                            \
    X(vkEnumerateInstanceVersion)                                                                  \
    X(vkEnumerateInstanceExtensionProperties)                                                      \
    X(vkEnumerateInstanceLayerProperties)                                                          \
    X(vkDestroyInstance)                                                                           \
    X(vkEnumeratePhysicalDevices)                                                                  \
    X(vkGetPhysicalDeviceProperties)                                                               \
    X(vkGetPhysicalDeviceFeatures2)                                                                \
    X(vkGetPhysicalDeviceMemoryProperties)                                                         \
    X(vkGetPhysicalDeviceQueueFamilyProperties)                                                    \
    X(vkGetPhysicalDeviceSurfaceSupportKHR)                                                        \
    X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR)                                                   \
    X(vkGetPhysicalDeviceSurfaceFormatsKHR)                                                        \
    X(vkGetPhysicalDeviceSurfacePresentModesKHR)                                                   \
    X(vkCreateDevice)                                                                              \
    X(vkDestroyDevice)                                                                             \
    X(vkGetDeviceQueue)                                                                            \
    X(vkDeviceWaitIdle)                                                                            \
    X(vkCreateDebugUtilsMessengerEXT)                                                              \
    X(vkDestroyDebugUtilsMessengerEXT)                                                             \
    X(vkCreateSwapchainKHR)                                                                        \
    X(vkDestroySwapchainKHR)                                                                       \
    X(vkGetSwapchainImagesKHR)                                                                     \
    X(vkAcquireNextImageKHR)                                                                       \
    X(vkQueuePresentKHR)                                                                           \
    X(vkQueueSubmit)                                                                               \
    X(vkQueueWaitIdle)                                                                             \
    X(vkCreateCommandPool)                                                                         \
    X(vkDestroyCommandPool)                                                                        \
    X(vkAllocateCommandBuffers)                                                                    \
    X(vkBeginCommandBuffer)                                                                        \
    X(vkEndCommandBuffer)                                                                          \
    X(vkResetCommandPool)                                                                          \
    X(vkCreateSemaphore)                                                                           \
    X(vkDestroySemaphore)                                                                          \
    X(vkCreateFence)                                                                               \
    X(vkDestroyFence)                                                                              \
    X(vkWaitForFences)                                                                             \
    X(vkResetFences)                                                                               \
    X(vkCreateImageView)                                                                           \
    X(vkDestroyImageView)                                                                          \
    X(vkCreateShaderModule)                                                                        \
    X(vkDestroyShaderModule)                                                                       \
    X(vkCreatePipelineLayout)                                                                      \
    X(vkDestroyPipelineLayout)                                                                     \
    X(vkCreateGraphicsPipelines)                                                                   \
    X(vkDestroyPipeline)                                                                           \
    X(vkCreateBuffer)                                                                              \
    X(vkDestroyBuffer)                                                                             \
    X(vkGetBufferMemoryRequirements)                                                               \
    X(vkAllocateMemory)                                                                            \
    X(vkFreeMemory)                                                                                \
    X(vkBindBufferMemory)                                                                          \
    X(vkMapMemory)                                                                                 \
    X(vkUnmapMemory)                                                                               \
    X(vkCreateDescriptorPool)                                                                      \
    X(vkDestroyDescriptorPool)                                                                     \
    X(vkCreateDescriptorSetLayout)                                                                 \
    X(vkDestroyDescriptorSetLayout)                                                                \
    X(vkAllocateDescriptorSets)                                                                    \
    X(vkUpdateDescriptorSets)                                                                      \
    X(vkCreateImage)                                                                               \
    X(vkDestroyImage)                                                                              \
    X(vkGetImageMemoryRequirements)                                                                \
    X(vkBindImageMemory)                                                                           \
    X(vkCreateSampler)                                                                             \
    X(vkDestroySampler)                                                                            \
    X(vkCmdCopyImageToBuffer)                                                                      \
    X(vkCmdCopyImage)                                                                              \
    X(vkCmdCopyBufferToImage)                                                                      \
    X(vkCmdPipelineBarrier)                                                                        \
    X(vkCmdBeginRendering)                                                                         \
    X(vkCmdEndRendering)                                                                           \
    X(vkCmdBindPipeline)                                                                           \
    X(vkCmdBindDescriptorSets)                                                                     \
    X(vkCmdPushConstants)                                                                          \
    X(vkCmdSetViewport)                                                                            \
    X(vkCmdSetScissor)                                                                             \
    X(vkCmdDraw)                                                                                   \
    X(vkCmdBeginDebugUtilsLabelEXT)                                                                \
    X(vkCmdEndDebugUtilsLabelEXT)

/// @brief 运行时解析的 Vulkan 入口点表。
struct VulkanApi {
    HMODULE module = nullptr;
    PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr = nullptr;

#define JEWEL_VULKAN_FIELD(name) PFN_##name name = nullptr;
    JEWEL_VULKAN_FUNCTIONS(JEWEL_VULKAN_FIELD)
#undef JEWEL_VULKAN_FIELD

    /// Resolves the instance and device entry points for `instance`. Returns
    /// false when a required function is missing.
    bool resolve(PFN_vkGetInstanceProcAddr getProcAddr, VkInstance instance);
};

/// Loads vulkan-1.dll once for the process. Returns nullptr and fills `error`
/// when the loader or the entry point is unavailable. The table is a process
/// singleton: resolve() fills in the instance-level entry points on first use.
VulkanApi* loadVulkan(std::string& error);

/// @brief Vulkan 结果码的名称。
/// @param[in] result 结果码。
/// @return 可读名称；未知值返回 `"VK_UNKNOWN"`。
const char* resultName(VkResult result) noexcept;

/// Converts a Vulkan result into a Result<void>, logging the failing call.
Result<void> check(VkResult result, std::string_view what);

/// First memory type that is supported by `typeBits` and has every property in
/// `properties`; nullptr when none matches.
std::optional<std::uint32_t> findMemoryType(const VulkanApi& api, VkPhysicalDevice device,
                                            std::uint32_t typeBits,
                                            VkMemoryPropertyFlags properties);

/// Transitions `image` into COLOR_ATTACHMENT_OPTIMAL and opens a rendering scope
/// that covers the whole extent.
void beginColorTarget(const VulkanApi& api, VkCommandBuffer commandBuffer, VkImage image,
                      VkImageView view, VkExtent2D extent);

/// @brief 重新打开目标，保留它已有的像素
///
/// 与 `beginColorTarget()` 相同，但不清屏：增量重绘要接着上一帧的内容往下画，
/// 图层合成则要接着半成品继续。`oldLayout` 是当前布局。
/// @param[in] api 入口点表。
/// @param[in] commandBuffer 命令缓冲。
/// @param[in] image 目标图像。
/// @param[in] view 目标视图。
/// @param[in] extent 目标范围。
/// @param[in] oldLayout 目标当前布局。
void beginColorTargetKeeping(const VulkanApi& api, VkCommandBuffer commandBuffer, VkImage image,
                             VkImageView view, VkExtent2D extent, VkImageLayout oldLayout);

/// Paints `area` with one triangle. Runs inside beginColorTarget()/beginColorTargetKeeping().
void drawClearTriangle(const VulkanApi& api, VkCommandBuffer commandBuffer, VkRect2D area,
                       const ClearColor& color, VkPipeline pipeline, VkPipelineLayout layout);

/// @brief 把常驻场景纹理整块拷贝到交换链图像
///
/// 源必须已经在 `TRANSFER_SRC_OPTIMAL`；目标从 `UNDEFINED` 转进、拷贝后转成
/// `PRESENT_SRC_KHR`。
/// @param[in] api 入口点表。
/// @param[in] commandBuffer 命令缓冲。
/// @param[in] source 拷贝源，布局为 `TRANSFER_SRC_OPTIMAL`。
/// @param[in] target 交换链图像，布局为 `UNDEFINED`。
/// @param[in] extent 图像范围，两者必须一致。
void copyColorTarget(const VulkanApi& api, VkCommandBuffer commandBuffer, VkImage source,
                     VkImage target, VkExtent2D extent);

/// Closes the rendering scope and transitions `image` to `finalLayout`.
/// Reopens a rendering scope on `image`, keeping the pixels it already holds.
///
/// Layer compositing suspends the parent target while a group renders off-screen and
/// resumes it afterwards; resuming must not discard the parent's pixels.
void resumeColorTarget(const VulkanApi& api, VkCommandBuffer commandBuffer, VkImage image,
                       VkImageView view, VkExtent2D extent);

/// @brief 两块矩形的交集，没有交集时返回零尺寸
/// @param[in] lhs 第一个矩形。
/// @param[in] rhs 第二个矩形。
/// @return 交集矩形。
VkRect2D intersectRect(const VkRect2D& lhs, const VkRect2D& rhs);

/// @brief 结束当前渲染作用域并转到 `finalLayout`。
void endColorTarget(const VulkanApi& api, VkCommandBuffer commandBuffer, VkImage image,
                    VkImageLayout finalLayout);

/// Per-frame uniform block the scene shader reads.
struct ScenePushConstants {
    float dipToNdc[2] = {0.0f, 0.0f};
    float paddingDip = 0.0f;
    /// Device pixels per DIP, for strokes that must not scale with the shape.
    float dpiScale = 1.0f;
    /// Image texture array index a batch samples; only image and distance-field
    /// batches read it, so a stale value on other batches is harmless.
    std::uint32_t imageSlot = 0;
};

/// Host visible, persistently mapped instance storage. One per frame in flight so
/// the CPU can run ahead of the GPU.
struct InstanceBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    void* mapped = nullptr;
    VkDeviceSize capacity = 0;
    VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
};

/// Layer budget of one atlas texture array; matches render::kMaxAtlasLayers.
inline constexpr std::uint32_t kAtlasLayers = kMaxAtlasLayers;
/// Atlas page edge the backend allocates. The CPU atlas defaults to the same size.
inline constexpr std::uint32_t kAtlasPageSize = 1024;

/// Image textures the shape pass samples, addressed as one descriptor array.
inline constexpr std::uint32_t kImageSlots = kMaxImageSlots;

/// One CPU bitmap resident on the GPU.
///
/// The bitmap is kept for identity comparison: a colliding hash must never make two
/// different images share a texture.
struct ImageTexture {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    Bitmap source;
    /// Last frame that sampled the texture; the oldest entry is evicted first.
    std::uint64_t lastFrame = 0;
};

/// One atlas texture array plus the upload bookkeeping.
struct AtlasTexture {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    /// Page edge in pixels; snapshots larger than this are skipped.
    std::uint32_t extent = 0;
    /// Uploaded version per page id, so unchanged pages are skipped.
    std::map<std::uint32_t, std::uint64_t> uploadedVersion;
};

/// Identifies one specialization of the glyph pipeline.
struct GlyphPipelineKey {
    VkFormat format = VK_FORMAT_UNDEFINED;
    GlyphFormat glyphFormat = GlyphFormat::Alpha8;

    /// @brief 按全部字段比较两个管线键。
    /// @param[in] other 待比较的键。
    /// @return 三路比较结果。
    auto operator<=>(const GlyphPipelineKey&) const = default;
};

/// Identifies one specialization of the scene pipeline.
struct ScenePipelineKey {
    VkFormat format = VK_FORMAT_UNDEFINED;
    SdfKind sdfKind = SdfKind::Box;
    MaterialKind materialKind = MaterialKind::Solid;
    ShapePaint paint = ShapePaint::Fill;

    /// @brief 按全部字段比较两个管线键。
    /// @param[in] other 待比较的键。
    /// @return 三路比较结果。
    auto operator<=>(const ScenePipelineKey&) const = default;
};

/// Colour attachment used by IOffscreenTarget implementations.
struct OffscreenImage {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkExtent2D extent{0, 0};
    VkFormat format = VK_FORMAT_UNDEFINED;
};

/// @brief 一个“飞行中”帧的命令与同步对象。
/// @brief 一个离屏图层目标
///
/// 尺寸与目标一致，按飞行帧槽缓存复用；只有真正出现顶层合成组时才分配。
struct LayerTarget {
    VkImage image = VK_NULL_HANDLE;         ///< 颜色附件。
    VkDeviceMemory memory = VK_NULL_HANDLE; ///< 绑定内存。
    VkImageView view = VK_NULL_HANDLE;      ///< 渲染与采样共用的视图。
    /// @brief 模糊金字塔：半分辨率的降采样源、水平中间结果、垂直结果
    ///
    /// 只有需要模糊的组才分配。模糊在半分辨率上做（填充面积降到四分之一），
    /// 结果由合成遍用双线性放大，视觉上与全分辨率高斯几乎无差别。
    VkImage blurImage = VK_NULL_HANDLE;
    VkDeviceMemory blurMemory = VK_NULL_HANDLE;
    VkImageView blurView = VK_NULL_HANDLE;
    VkImage blurScratchImage = VK_NULL_HANDLE;
    VkDeviceMemory blurScratchMemory = VK_NULL_HANDLE;
    VkImageView blurScratchView = VK_NULL_HANDLE;
    VkImage blurResultImage = VK_NULL_HANDLE;
    VkDeviceMemory blurResultMemory = VK_NULL_HANDLE;
    VkImageView blurResultView = VK_NULL_HANDLE;
    /// @brief 背景捕获（模糊画刷）
    ///
    /// 只有需要背景模糊的组才分配：父目标当前位置的内容先拷贝到它，模糊后再作为
    /// 组的背板。拷贝要求展开到 `blurImage` 之外单独一张，因为组内容还要用 `image`。
    VkImage backdropImage = VK_NULL_HANDLE;
    VkDeviceMemory backdropMemory = VK_NULL_HANDLE;
    VkImageView backdropView = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED; ///< 颜色格式，与父目标一致。
    VkExtent2D extent{0, 0};               ///< 目标尺寸，单位像素。
};

/// @brief 一个“飞行中”帧的命令与同步对象。
struct VulkanFrame {
    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    VkSemaphore imageAvailable = VK_NULL_HANDLE;
    VkSemaphore renderFinished = VK_NULL_HANDLE;
    VkFence inFlight = VK_NULL_HANDLE;
};

/// @brief 一次场景绘制允许写入的范围
///
/// 增量重绘只重画脏区：清屏、条目批次与图层合成都被裁到这一块矩形里，目标其余
/// 像素保留上一帧的内容。整屏重绘时它就是整个目标。
struct ScenePassLimit {
    VkRect2D rect{};         ///< 允许写入的像素范围，单位设备像素。
    bool partial = false;    ///< 为真时只清 `rect`，不清整屏。
    VkImageLayout currentLayout = VK_IMAGE_LAYOUT_UNDEFINED; ///< 目标当前布局（仅 `partial` 用）。
};

/// @brief 一帧最多分几趟绘制脏区
///
/// 脏区分散时按矩形分别绘制：一个并集剪刀会把两块之间没变的区域也重画。趟数太少
/// 省不下多少，太多则让命令缓冲与状态切换的开销盖过收益。
inline constexpr std::size_t kMaxDamagePasses = 4;

/// @brief Vulkan 设备的前向声明。
class VulkanDevice;

/// @brief Vulkan 交换链实现。
///
/// @par 线程安全
/// 仅限 UI/渲染所有者线程；创建与重建必须在同一线程。
class VulkanSwapchain final : public ISwapchain {
public:
    /// @brief 构造交换链描述。
    /// @param[in] api 入口点表，必须比交换链存活更久。
    /// @param[in] device 所属设备。
    /// @param[in] desc 交换链参数。
    VulkanSwapchain(const VulkanApi& api, VulkanDevice& device, const SwapchainDesc& desc);

    /// @brief 销毁交换链与表面。
    ~VulkanSwapchain() override;

    /// @brief 禁止复制：交换链拥有原生句柄。
    VulkanSwapchain(const VulkanSwapchain&) = delete;

    /// @brief 禁止复制赋值：交换链拥有原生句柄。
    VulkanSwapchain& operator=(const VulkanSwapchain&) = delete;

    /// @brief 当前交换链信息。
    /// @return 信息引用。
    const SwapchainInfo& info() const override { return info_; }

    /// @brief 请求下一帧按新尺寸重建。
    /// @param[in] width 客户区宽度，单位设备像素。
    /// @param[in] height 客户区高度，单位设备像素。
    void requestResize(std::uint32_t width, std::uint32_t height) override;

    /// @brief 是否存在待处理的尺寸变化。
    /// @return 待处理时为 `true`。
    bool isResizePending() const override {
        return pendingWidth_ != info_.width || pendingHeight_ != info_.height;
    }

    /// @brief 创建表面与首个交换链。
    /// @return 成功或错误。
    Result<void> create();

    /// @brief 重建交换链图像。
    ///
    /// 未设置 `force` 时只在请求过 resize 时执行；`force` 处理表面自行失效的
    /// 情况（窗口 resize、DPI 变化、驱动决定）。
    /// @param[in] force 是否强制重建。
    /// @return 成功或错误。
    Result<void> rebuild(bool force = false);

    /// @brief 销毁交换链资源。
    void destroy();

    /// @brief 原生交换链句柄。
    /// @return Vulkan 句柄；未创建时为 `VK_NULL_HANDLE`。
    VkSwapchainKHR handle() const { return swapchain_; }

    /// @brief 交换链图像格式。
    /// @return 图像格式。
    VkFormat format() const { return format_; }

    /// @brief 交换链图像视图。
    /// @return 视图列表。
    const std::vector<VkImageView>& imageViews() const { return imageViews_; }

    /// @brief 交换链图像。
    /// @return 图像列表。
    const std::vector<VkImage>& images() const { return images_; }

    /// @brief 交换链范围。
    /// @return 当前尺寸，单位设备像素。
    VkExtent2D extent() const { return extent_; }

    /// @brief 常驻场景纹理
    ///
    /// 交换链图像的内容不保证跨帧保留，所以"只重画脏区"需要一张常驻纹理：每帧把
    /// 场景画进这里，再整块拷贝到当前交换链图像。纹理随交换链一起重建，重建后
    /// `valid` 为 `false`，下一帧必须整屏重绘。
    struct SceneTarget {
        OffscreenImage image;          ///< 颜色附件，也是拷贝源。
        bool valid = false;            ///< 纹理里是否有可用的上一帧内容。
        float dpiScale = 0.0f;         ///< 产出内容时的缩放；变化时必须整屏重绘。
    };

    /// @brief 交换链图像能否作为拷贝目标
    /// @return 支持 `VK_IMAGE_USAGE_TRANSFER_DST_BIT` 时为 `true`。
    bool canCopyIntoImages() const { return transferDst_; }

    /// @brief 按当前范围与格式准备常驻场景纹理
    /// @return 成功或错误。
    Result<void> ensureSceneTarget();

    /// @brief 释放常驻场景纹理。
    void destroySceneTarget();

    /// @brief 常驻场景纹理。
    /// @return 纹理与有效性标记。
    SceneTarget& sceneTarget() { return sceneTarget_; }

private:
    Result<void> createSurface();
    Result<void> createImages();

    const VulkanApi& api_;
    VulkanDevice& device_;
    SwapchainDesc desc_;
    SwapchainInfo info_;

    std::uint32_t pendingWidth_ = 0;
    std::uint32_t pendingHeight_ = 0;

    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    VkFormat format_ = VK_FORMAT_UNDEFINED;
    VkExtent2D extent_{0, 0};
    std::vector<VkImage> images_;
    std::vector<VkImageView> imageViews_;
    SceneTarget sceneTarget_;
    bool transferDst_ = false;
};

/// @brief Vulkan 渲染设备实现。
///
/// @par 线程安全
/// 初始化、关闭与编码必须在所有者线程；`waitIdle()` 可从其他线程调用。
/// @par 生命周期
/// 必须比它创建的交换链、离屏目标与场景资源存活更久。
class VulkanDevice final : public IRenderDevice {
public:
    /// @brief 构造未初始化的设备。
    VulkanDevice();

    /// @brief 关闭并销毁设备。
    ~VulkanDevice() override;

    friend class VulkanSwapchain;

    /// @brief 初始化 Vulkan 实例、设备与队列。
    /// @param[in] desc 设备参数。
    /// @return 成功或错误。
    Result<void> initialize(const DeviceDesc& desc) override;

    /// @brief 等待空闲并释放全部资源。
    void shutdown() override;

    /// @brief 设备信息。
    /// @return 信息引用。
    const DeviceInfo& info() const override { return info_; }

    /// @brief 设备是否已丢失。
    /// @return 已丢失时为 `true`。
    bool isDeviceLost() const override { return deviceLost_; }

    /// @brief 创建交换链。
    /// @param[in] desc 交换链参数。
    /// @return 新交换链或错误。
    Result<std::unique_ptr<ISwapchain>> createSwapchain(const SwapchainDesc& desc) override;

    /// @brief 创建离屏渲染目标。
    /// @param[in] desc 目标参数。
    /// @return 新目标或错误。
    Result<std::unique_ptr<IOffscreenTarget>> createOffscreenTarget(
        const OffscreenDesc& desc) override;

    /// @brief 把场景编码到离屏目标。
    /// @param[in,out] target 目标。
    /// @param[in] scene 场景快照。
    /// @return 成功或错误。
    Result<void> encodeOffscreen(IOffscreenTarget& target, const SceneSnapshot& scene) override;

    /// @brief 把场景编码到交换链。
    /// @param[in,out] target 交换链。
    /// @param[in] scene 场景快照。
    /// @return 成功或错误。
    Result<void> encodeFrame(ISwapchain& target, const SceneSnapshot& scene) override;

    /// @brief 等待 GPU 空闲。
    /// @return 成功或错误。
    Result<void> waitIdle() override;

    /// Validation messages seen since initialize(); diagnostics only.
    std::uint32_t validationErrorCount() const override { return validationErrors_; }

    /// @brief 最近一帧重画了多少
    /// @return 最近一帧的绘制范围。
    FramePass lastPass() const override { return lastPass_; }

    // 与交换链和帧代码共享的内部访问器。
    /// @brief 入口点表。
    /// @return 入口点表引用。
    const VulkanApi& api() const { return *api_; }

    /// @brief 原生实例。
    /// @return Vulkan 实例。
    VkInstance instance() const { return instance_; }

    /// @brief 物理设备。
    /// @return 物理设备句柄。
    VkPhysicalDevice physicalDevice() const { return physicalDevice_; }

    /// @brief 逻辑设备。
    /// @return 逻辑设备句柄。
    VkDevice device() const { return device_; }

    /// @brief 图形/呈现队列。
    /// @return 队列句柄。
    VkQueue queue() const { return queue_; }

    /// @brief 队列族索引。
    /// @return 队列族索引。
    std::uint32_t queueFamily() const { return queueFamily_; }

    /// @brief 记录一次验证层错误。
    void countValidationError() { ++validationErrors_; }

    /// @brief 标记设备丢失并返回错误。
    /// @return 设备丢失错误。
    Result<void> noteDeviceLost();

    /// @brief 首次使用时创建指定格式的清除管线。
    /// @param[in] format 目标格式。
    /// @return 成功或错误。
    Result<void> ensurePipeline(VkFormat format);

    /// @brief 销毁清除管线。
    void destroyPipeline();

    // --- 场景资源（pipeline.cpp、descriptor_set.cpp、instance_buffer.cpp）
    /// @brief 场景管线布局。
    /// @return 管线布局或错误。
    Result<VkPipelineLayout> scenePipelineLayout();

    /// @brief 取得或创建场景管线。
    /// @param[in] format 目标格式。
    /// @param[in] sdfKind 形状距离函数。
    /// @param[in] materialKind 材质种类。
    /// @param[in] paint 绘制方式。
    /// @return 管线或错误。
    Result<VkPipeline> scenePipeline(VkFormat format, SdfKind sdfKind, MaterialKind materialKind,
                                     ShapePaint paint);

    /// @brief 预先创建高频交互使用的场景管线变体。
    ///
    /// 着色器管线在驱动里首次创建可能耗时十几毫秒；把点击水波纹（径向渐变填充）与
    /// 浮层阴影这类首次交互才出现的变体提前建好，避免动画首帧出现一次性卡顿。
    /// @param[in] format 目标颜色格式。
    void warmScenePipelines(VkFormat format);

    /// @brief 销毁全部场景管线。
    void destroyScenePipelines();

    /// @brief 字形管线布局，与场景管线共享描述符集布局。
    /// @return 管线布局或错误。
    Result<VkPipelineLayout> glyphPipelineLayout();

    /// @brief 取得或创建字形管线。
    /// @param[in] format 目标格式。
    /// @param[in] glyphFormat 字形格式。
    /// @return 管线或错误。
    Result<VkPipeline> glyphPipeline(VkFormat format, GlyphFormat glyphFormat);

    /// @brief 首次使用时创建采样器与两个图集纹理数组。
    /// @return 成功或错误。
    Result<void> ensureAtlasTextures();

    /// @brief 首次使用时创建场景描述符集。
    /// @return 成功或错误。
    Result<void> ensureSceneDescriptorSet();

    /// @brief 销毁场景描述符。
    void destroySceneDescriptors();

    /// @brief 上传指定槽的实例并让描述符集指向它们。
    /// @param[in] slot 飞行槽索引。
    /// @param[in] instances 实例数据。
    /// @return 成功或错误。
    Result<void> uploadInstances(std::uint32_t slot, std::span<const InstanceData> instances);

    /// @brief 销毁实例缓冲。
    void destroyInstanceBuffers();

    // --- 字形资源（text_atlas.cpp）
    /// @brief 把指定槽的字形四边形上传到独立存储缓冲。
    /// @param[in] slot 飞行槽索引。
    /// @param[in] glyphs 字形实例。
    /// @return 成功或错误。
    Result<void> uploadGlyphs(std::uint32_t slot, std::span<const GlyphInstance> glyphs);

    /// @brief 把变化的图集页面复制到纹理数组。
    ///
    /// 作为独立提交运行，因此调用方必须在录制帧之前上传。
    /// @param[in] pages 页面快照。
    /// @return 成功或错误。
    Result<void> uploadAtlasPages(const std::vector<AtlasPageSnapshot>& pages);

    /// @brief 销毁字形资源。
    void destroyGlyphResources();

    // --- 图像纹理（image_texture.cpp）
    /// @brief 把本帧要采样的位图放到 GPU，并让每个图像槽的描述符集指向它们。
    ///
    /// 位图按身份缓存，未变化的纹理不会重传；必须在 `uploadInstances()` 之后调用，
    /// 因为图像槽的描述符集同时引用该飞行槽的实例缓冲。
    /// @param[in] slot 飞行槽索引。
    /// @param[in] images 本帧采样的位图，下标即 `BatchKey::imageSlot`。
    /// @return 成功或错误。
    Result<void> uploadImages(std::uint32_t slot, const std::vector<Bitmap>& images);

    /// @brief 在已上传的纹理里查找位图的视图。
    ///
    /// 只查缓存，不创建也不上传：调用发生在命令录制期间，不能再次提交工作。
    /// @param[in] bitmap 位图。
    /// @return 纹理视图；该位图本帧未上传时为空。
    VkImageView uploadedImageView(const Bitmap& bitmap) const;

    /// @brief 销毁图像纹理、采样器与图像槽描述符。
    void destroyImageResources();

    /// @brief 取得或创建 `bitmap` 对应的 GPU 纹理。
    ///
    /// 按位图身份查找缓存；未命中时创建一张 sRGB 纹理并上传像素。最近使用时间
    /// 随帧推进，缓存超限时最久未用的条目会被回收。
    /// @param[in] bitmap 要采样的位图。
    /// @return 纹理下标；位图退化或创建失败时返回 `std::nullopt`。
    std::optional<std::uint32_t> imageTextureFor(const Bitmap& bitmap);

    /// @brief 在缓存中查找位图并标记本帧使用。
    std::optional<std::uint32_t> findImageTexture(const Bitmap& bitmap);

    /// @brief 创建 GPU 纹理资源但不提交像素（批量上传时先收集，再统一提交）。
    std::optional<std::uint32_t> createImageTexture(const Bitmap& bitmap);

    /// @brief 用一次暂存分配与一次提交上传若干新建纹理。
    Result<void> uploadImageTextures(const std::vector<std::uint32_t>& indices);

    /// @brief 首次使用时创建图像采样器。
    /// @return 成功或错误。
    Result<void> ensureImageSampler();

    /// @brief 把已上传场景的批次记录到打开的渲染作用域。
    /// @param[in] commandBuffer 目标命令缓冲。
    /// @param[in] scene 已构建场景。
    /// @param[in] slot 飞行槽索引。
    /// @param[in] format 目标格式。
    /// @param[in] extent 目标范围。
    /// @param[in] dpiScale 设备像素每 DIP，决定抗锯齿边缘。
    /// @return 成功或错误。
    /// @param[in] firstInstance 形状实例起点。
    /// @param[in] instanceCount 形状实例数。
    /// @param[in] firstGlyph 字形实例起点。
    /// @param[in] glyphCount 字形实例数。
    Result<void> recordBatches(VkCommandBuffer commandBuffer, const BuiltScene& scene,
                               std::uint32_t slot, VkFormat format, VkExtent2D extent,
                               float dpiScale, std::uint32_t firstInstance,
                               std::uint32_t instanceCount, std::uint32_t firstGlyph,
                               std::uint32_t glyphCount);

    // 同步一次性提交，供离屏渲染与回读使用。
    /// @brief 开始一次性命令缓冲。
    /// @return 命令缓冲或错误。
    Result<VkCommandBuffer> beginUtilityCommands();

    /// @brief 结束并提交一次性命令缓冲。
    /// @param[in] commandBuffer 命令缓冲。
    /// @return 成功或错误。
    Result<void> endUtilityCommands(VkCommandBuffer commandBuffer);

/// @brief 把整帧（含离屏图层）渲染到 `targetImage`。
    ///
    /// 返回时目标上的渲染作用域仍然打开，调用方按常规用 `endColorTarget()` 收尾。
/// 增量重绘时只清、只画 `scenePass_` 里的矩形，其余像素保持目标上的原样。
    /// @param[in] commandBuffer 命令缓冲。
    /// @param[in] scene 已构建的场景。
    /// @param[in] slot 飞行帧槽。
    /// @param[in] format 目标格式。
    /// @param[in] extent 目标范围。
    /// @param[in] targetImage 目标图像。
    /// @param[in] targetView 目标视图。
    /// @param[in] dpiScale 设备像素每 DIP。
    /// @param[in] clearColor 清屏色。
/// @param[in] limit 本帧允许写入的范围；`partial` 为真时保留目标其余内容。
/// @param[in] passes 分趟绘制的范围；为空或只有一项时按 `limit.rect` 一趟画完。
    /// @return 成功或错误。
    Result<void> recordScene(VkCommandBuffer commandBuffer, const BuiltScene& scene,
                             std::uint32_t slot, VkFormat format, VkExtent2D extent,
                             VkImage targetImage, VkImageView targetView, float dpiScale,
                         const ClearColor& clearColor, const ScenePassLimit& limit = {},
                         std::span<const VkRect2D> passes = {});

    /// @brief 渲染一个顶层图层并与父目标交换填充。
    /// @param[in] commandBuffer 命令缓冲。
    /// @param[in] scene 已构建的场景。
    /// @param[in] index 图层在 `BuiltScene::layers` 中的下标。
    /// @param[in] slot 飞行帧槽。
    /// @param[in] format 目标格式。
    /// @param[in] extent 目标范围。
    /// @param[in] dpiScale 设备像素每 DIP。
    /// @param[in] targetImage 父目标图像。
    /// @param[in] targetView 父目标视图。
    /// @return 成功或错误。
    Result<void> compositeLayer(VkCommandBuffer commandBuffer, const BuiltScene& scene,
                                std::uint32_t index, std::uint32_t slot, VkFormat format,
                                VkExtent2D extent, float dpiScale, VkImage targetImage,
                                VkImageView targetView);

    /// @brief 把 `[begin, end)` 区间里的条目与子组画进 `targetImage`。
    /// @param[in] commandBuffer 命令缓冲。
    /// @param[in] scene 已构建的场景。
    /// @param[in] parent 要处理的那一层的直接子组所属的父组（顶层用 `kRootLayerSpan`）。
    /// @param[in] begin 区间起点（实例下标）。
    /// @param[in] end 区间终点（不含）。
    /// @param[in] slot 飞行帧槽。
    /// @param[in] format 目标格式。
    /// @param[in] extent 目标范围。
    /// @param[in] dpiScale 设备像素每 DIP。
    /// @param[in] targetImage 目标图像。
    /// @param[in] targetView 目标视图。
    /// @return 成功或错误。
    Result<void> recordLayerContent(VkCommandBuffer commandBuffer, const BuiltScene& scene,
                                    std::uint32_t parent, std::uint32_t begin, std::uint32_t end,
                                    std::uint32_t slot, VkFormat format, VkExtent2D extent,
                                    float dpiScale, VkImage targetImage, VkImageView targetView);

    /// @brief 合成管线布局与描述符集。
    /// @return 管线布局或错误。
    Result<VkPipelineLayout> composePipelineLayout();

    /// @brief 取或创建目标格式的合成管线。    /// @param[in] format 目标格式。
    /// @param[in] pass 通道：0 直通合成、1 预乘合成、2 高斯模糊。
    /// @return 管线或错误。
    Result<VkPipeline> composePipeline(VkFormat format, std::uint32_t pass);

    /// @brief 销毁合成资源。
    void destroyComposeResources();

    /// @brief 取或创建离屏图层目标。
    /// @param[in] slot 飞行帧槽。
    /// @param[in] depth 嵌套深度，上限 `kMaxComposeLayers - 1`；同一时刻每一层都要
    ///            自己的纹理，所以按深度而不是图层序号分配。
    /// @param[in] extent 目标范围。
    /// @param[in] format 目标格式：图层纹理必须与父目标一致，管线才能复用。
    /// @return 目标或错误。
    Result<LayerTarget*> layerTarget(std::uint32_t slot, std::uint32_t depth, VkExtent2D extent,
                                     VkFormat format);

    /// @brief 半分辨率可分离高斯：降采样 → 水平 → 垂直，结果留在 `layer.blurResult*`
    /// @param[in] commandBuffer 命令缓冲。
    /// @param[in] extent 目标范围（全分辨率）。
    /// @param[in] format 目标格式。
    /// @param[in] sigma 标准差，单位全分辨率像素。
    /// @param[in] sampler 采样器，决定背景越界时的边缘方式。
    /// @param[in] scissor 需要有效像素的区域（全分辨率）：模糊只在它内部采样与写入。
    /// @param[in] downSet 读取源纹理的描述符集（必须已绑定源视图）。
    /// @param[in] layer 目标图层；三张半分辨率纹理按需创建。
    /// @param[in] halfSet 读取降采样结果的描述符集。
    /// @param[in] scratchSet 读取水平结果的描述符集。
    /// @return 成功或错误。
    Result<void> blurTexture(VkCommandBuffer commandBuffer, VkExtent2D extent, VkFormat format,
                             float sigma, VkSampler sampler, VkRect2D scissor,
                             VkDescriptorSet downSet, LayerTarget& layer,
                             VkDescriptorSet halfSet, VkDescriptorSet scratchSet);

    /// @brief 按需创建图层目标的半分辨率模糊纹理。
    /// @param[in] layer 目标图层。
    /// @return 成功或错误。
    Result<void> ensureBlurTargets(LayerTarget& layer);

    /// @brief 把父目标的一块区域拷贝进图层的背景纹理（模糊画刷的背景捕获）。
    /// @param[in] commandBuffer 命令缓冲。
    /// @param[in] targetImage 父目标图像，处于颜色附件布局。
    /// @param[in] layer 目标图层；背景纹理按需创建。
    /// @param[in] region 要捕获的区域（设备像素），已按目标范围裁剪。
    /// @return 成功或错误。
    Result<void> captureBackdrop(VkCommandBuffer commandBuffer, VkImage targetImage,
                                 LayerTarget& layer, VkRect2D region);

private:
    Result<void> createInstance(const DeviceDesc& desc);
    Result<void> ensureDevice(VkSurfaceKHR surface);
    Result<void> pickPhysicalDevice(VkSurfaceKHR surface);
    Result<void> createLogicalDevice();
    Result<void> createFrameSlots();
    Result<void> encodeFrameImpl(ISwapchain& target, const SceneSnapshot& scene);
    void checkOwnerThread(std::string_view what) const;

    /// @brief 一帧的写入计划
    struct PassPlan {
        ScenePassLimit limit; ///< 目标状态与整屏时的范围；`limit.partial` 为假表示整屏重绘。
        /// 分趟绘制时的范围；`count == 0` 表示按 `limit.rect` 一趟画完。
        std::array<VkRect2D, kMaxDamagePasses> rects{};
        std::size_t count = 0;
        bool draw = true; ///< 为假时目标里的内容已经是最新的，跳过绘制。
    };

    /// @brief 按快照的脏区决定这一帧要画多少
    /// @param[in] scene 场景快照。
    /// @param[in] built 已构建的场景：图层里的模糊会把影响范围扩到条目之外。
    /// @param[in] extent 目标范围。
    /// @param[in] currentLayout 目标在上一帧结束时停留的布局。
    /// @param[in] hasContent 目标里是否有可用的上一帧内容。
    /// @return 写入计划。
    PassPlan planPass(const SceneSnapshot& scene, const BuiltScene& built, VkExtent2D extent,
                      VkImageLayout currentLayout, bool hasContent);

    /// @brief 创建一张设备本地的颜色纹理（图层纹理与常驻场景纹理共用）
    /// @param[in] extent 纹理范围，单位设备像素。
    /// @param[in] format 颜色格式。
    /// @param[out] out 纹理的句柄与视图，成功时填好。
    /// @return 成功或错误。
    Result<void> createTexture(VkExtent2D extent, VkFormat format, OffscreenImage& out);

    /// @brief 销毁 `createTexture()` 创建的纹理。
    /// @param[in,out] image 纹理；销毁后句柄清零。
    void destroyTexture(OffscreenImage& image);

    VulkanApi* api_ = nullptr;
    DeviceDesc desc_;    DeviceInfo info_;

    VkInstance instance_ = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debugMessenger_ = VK_NULL_HANDLE;

    VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue queue_ = VK_NULL_HANDLE;
    std::uint32_t queueFamily_ = 0;

    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    VkPipeline pipeline_ = VK_NULL_HANDLE;
    VkFormat pipelineFormat_ = VK_FORMAT_UNDEFINED;
    VkFormat warmedScenePipelineFormat_ = VK_FORMAT_UNDEFINED;

    VkPipelineLayout sceneLayout_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout sceneSetLayout_ = VK_NULL_HANDLE;
    VkDescriptorPool sceneDescriptorPool_ = VK_NULL_HANDLE;
    std::map<ScenePipelineKey, VkPipeline> scenePipelines_;
    std::array<InstanceBuffer, kFramesInFlight> instanceBuffers_{};

    // Glyph pass: its own layout, pipelines, instance buffers and atlas arrays. All
    // of it shares the descriptor set layout with the scene pass.
    VkPipelineLayout glyphLayout_ = VK_NULL_HANDLE;
    std::map<GlyphPipelineKey, VkPipeline> glyphPipelines_;
    std::array<InstanceBuffer, kFramesInFlight> glyphBuffers_{};
    VkSampler atlasSampler_ = VK_NULL_HANDLE;
    /// Coverage and distance pages share one R8 array; color pages use an RGBA8 one.
    AtlasTexture coverageAtlas_;
    AtlasTexture colorAtlas_;

    // Image pass: one sRGB texture per CPU bitmap, addressed as the descriptor
    // array at binding 3 of the scene set.
    VkSampler imageSampler_ = VK_NULL_HANDLE;
    std::vector<ImageTexture> imageTextures_;
    /// 1x1 white texture every set binds at slot 3: the shader indexes the array
    /// even when the variant never samples it.
    std::optional<std::uint32_t> dummyImage_;
    /// Monotonic frame counter used by the image texture cache.
    std::uint64_t imageFrame_ = 0;

    VkCommandPool utilityPool_ = VK_NULL_HANDLE;
    VkFence utilityFence_ = VK_NULL_HANDLE;

    std::array<VulkanFrame, kFramesInFlight> frames_{};
    // --- 图层合成（layer.cpp）
    /// @brief 同一时刻（同一条父链上）最多几个离屏图层：即嵌套深度上限。
    static constexpr std::uint32_t kMaxComposeLayers = 8;
    /// @brief 每个飞行帧槽最多几个离屏图层。描述符集按图层序号分配，同一帧里
    ///        已经录制过绘制的集合不能再写，因此不能像纹理那样按深度复用。
    static constexpr std::uint32_t kMaxFrameLayers = 64;

    VkPipelineLayout composeLayout_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout composeSetLayout_ = VK_NULL_HANDLE;
    VkDescriptorPool composePool_ = VK_NULL_HANDLE;
    /// @brief 合成采样器，下标与 `EdgeMode` 对应：0 Clamp、1 Mirror、2 Wrap
    std::array<VkSampler, 3> composeSamplers_{};
    std::map<std::pair<VkFormat, std::uint32_t>, VkPipeline> composePipelines_;
    /// 下标为 [飞行帧槽][图层序号]，录制时逐次更新它指向的图层纹理。
    std::vector<std::vector<VkDescriptorSet>> composeSets_;
    /// 下标为 slot * kMaxComposeLayers + 深度。
    std::vector<LayerTarget> layerTargets_;

    std::uint32_t frameIndex_ = 0;

    /// 跨帧复用的压平缓存：大场景按不可变块复用压平结果
    SceneFlattenCache flattenCache_;
    /// 缓存输出，按帧复用容量，避免每帧重新分配实例缓冲
    BuiltScene built_;

    /// 本帧允许写入的范围：`recordScene()` 设置，条目批次与图层合成读取
    ScenePassLimit scenePass_;
    /// 最近一帧重画了多少，供诊断与测试读取
    FramePass lastPass_;

    bool deviceLost_ = false;
    std::uint32_t validationErrors_ = 0;
    std::thread::id ownerThread_{};
};

} // namespace jewel::render::vulkan
