#pragma once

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

/// Paints the whole target with one triangle. Runs inside beginColorTarget().
void drawClearTriangle(const VulkanApi& api, VkCommandBuffer commandBuffer, VkExtent2D extent,
                       const ClearColor& color, VkPipeline pipeline, VkPipelineLayout layout);

/// Closes the rendering scope and transitions `image` to `finalLayout`.
void endColorTarget(const VulkanApi& api, VkCommandBuffer commandBuffer, VkImage image,
                    VkImageLayout finalLayout);

/// Per-frame uniform block the scene shader reads.
struct ScenePushConstants {
    float dipToNdc[2] = {0.0f, 0.0f};
    float paddingDip = 0.0f;
    /// Device pixels per DIP, for strokes that must not scale with the shape.
    float dpiScale = 1.0f;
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

    auto operator<=>(const GlyphPipelineKey&) const = default;
};

/// Identifies one specialization of the scene pipeline.
struct ScenePipelineKey {
    VkFormat format = VK_FORMAT_UNDEFINED;
    SdfKind sdfKind = SdfKind::Box;
    MaterialKind materialKind = MaterialKind::Solid;
    ShapePaint paint = ShapePaint::Fill;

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

struct VulkanFrame {
    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    VkSemaphore imageAvailable = VK_NULL_HANDLE;
    VkSemaphore renderFinished = VK_NULL_HANDLE;
    VkFence inFlight = VK_NULL_HANDLE;
};

class VulkanDevice;

class VulkanSwapchain final : public ISwapchain {
public:
    VulkanSwapchain(const VulkanApi& api, VulkanDevice& device, const SwapchainDesc& desc);
    ~VulkanSwapchain() override;

    VulkanSwapchain(const VulkanSwapchain&) = delete;
    VulkanSwapchain& operator=(const VulkanSwapchain&) = delete;

    const SwapchainInfo& info() const override { return info_; }
    void requestResize(std::uint32_t width, std::uint32_t height) override;
    bool isResizePending() const override {
        return pendingWidth_ != info_.width || pendingHeight_ != info_.height;
    }

    /// Creates the surface and the first swapchain.
    Result<void> create();
    /// Recreates the images. Without `force` it only runs when a resize was
    /// requested; `force` handles surfaces that went out of date on their own
    /// (window resize, DPI change, driver decision).
    Result<void> rebuild(bool force = false);
    void destroy();

    VkSwapchainKHR handle() const { return swapchain_; }
    VkFormat format() const { return format_; }
    const std::vector<VkImageView>& imageViews() const { return imageViews_; }
    const std::vector<VkImage>& images() const { return images_; }
    VkExtent2D extent() const { return extent_; }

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
};

class VulkanDevice final : public IRenderDevice {
public:
    VulkanDevice();
    ~VulkanDevice() override;

    friend class VulkanSwapchain;

    Result<void> initialize(const DeviceDesc& desc) override;
    void shutdown() override;
    const DeviceInfo& info() const override { return info_; }
    bool isDeviceLost() const override { return deviceLost_; }
    Result<std::unique_ptr<ISwapchain>> createSwapchain(const SwapchainDesc& desc) override;
    Result<std::unique_ptr<IOffscreenTarget>> createOffscreenTarget(
        const OffscreenDesc& desc) override;
    Result<void> encodeOffscreen(IOffscreenTarget& target, const SceneSnapshot& scene) override;
    Result<void> encodeFrame(ISwapchain& target, const SceneSnapshot& scene) override;
    Result<void> waitIdle() override;

    /// Validation messages seen since initialize(); diagnostics only.
    std::uint32_t validationErrorCount() const override { return validationErrors_; }

    // Internal accessors shared with the swapchain and frame code.
    const VulkanApi& api() const { return *api_; }
    VkInstance instance() const { return instance_; }
    VkPhysicalDevice physicalDevice() const { return physicalDevice_; }
    VkDevice device() const { return device_; }
    VkQueue queue() const { return queue_; }
    std::uint32_t queueFamily() const { return queueFamily_; }
    void countValidationError() { ++validationErrors_; }
    Result<void> noteDeviceLost();

    /// Creates the clear pipeline for `format` on first use.
    Result<void> ensurePipeline(VkFormat format);
    void destroyPipeline();

    // --- Scene resources (pipeline.cpp, descriptor_set.cpp, instance_buffer.cpp)
    Result<VkPipelineLayout> scenePipelineLayout();
    Result<VkPipeline> scenePipeline(VkFormat format, SdfKind sdfKind, MaterialKind materialKind,
                                     ShapePaint paint);
    void destroyScenePipelines();

    /// Glyph pipeline variants live beside the scene ones and share the set layout.
    Result<VkPipelineLayout> glyphPipelineLayout();
    Result<VkPipeline> glyphPipeline(VkFormat format, GlyphFormat glyphFormat);

    /// Creates the sampler and the two atlas texture arrays on first use.
    Result<void> ensureAtlasTextures();

    Result<void> ensureSceneDescriptorSet();
    void destroySceneDescriptors();

    /// Uploads the instances for `slot` and points its descriptor set at them.
    Result<void> uploadInstances(std::uint32_t slot, std::span<const InstanceData> instances);
    void destroyInstanceBuffers();

    // --- Glyph resources (text_atlas.cpp)
    /// Uploads the glyph quads for `slot` into its own storage buffer.
    Result<void> uploadGlyphs(std::uint32_t slot, std::span<const GlyphInstance> glyphs);
    /// Copies every changed atlas page into the texture arrays. Runs as its own
    /// submission, so callers must upload before recording a frame.
    Result<void> uploadAtlasPages(const std::vector<AtlasPageSnapshot>& pages);
    void destroyGlyphResources();

    /// Records the batches of an already uploaded scene into an open rendering
    /// scope. `dpiScale` sets the anti-aliasing fringe.
    Result<void> recordBatches(VkCommandBuffer commandBuffer, const BuiltScene& scene,
                               std::uint32_t slot, VkFormat format, VkExtent2D extent,
                               float dpiScale);

    // Synchronous one-shot submission, used by off-screen rendering and readback.
    Result<VkCommandBuffer> beginUtilityCommands();
    Result<void> endUtilityCommands(VkCommandBuffer commandBuffer);

private:
    Result<void> createInstance(const DeviceDesc& desc);
    Result<void> ensureDevice(VkSurfaceKHR surface);
    Result<void> pickPhysicalDevice(VkSurfaceKHR surface);
    Result<void> createLogicalDevice();
    Result<void> createFrameSlots();
    Result<void> encodeFrameImpl(ISwapchain& target, const SceneSnapshot& scene);
    void checkOwnerThread(std::string_view what) const;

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
    VkCommandPool utilityPool_ = VK_NULL_HANDLE;
    VkFence utilityFence_ = VK_NULL_HANDLE;

    std::array<VulkanFrame, kFramesInFlight> frames_{};
    std::uint32_t frameIndex_ = 0;

    bool deviceLost_ = false;
    std::uint32_t validationErrors_ = 0;
    std::thread::id ownerThread_{};
};

} // namespace jewel::render::vulkan
