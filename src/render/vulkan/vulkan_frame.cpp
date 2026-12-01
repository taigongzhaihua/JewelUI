#include "render/vulkan/vulkan_internal.hpp"

namespace jewel::render::vulkan {

Result<void> VulkanDevice::createFrameSlots() {
    for (VulkanFrame& frame : frames_) {
        VkCommandPoolCreateInfo pool{};
        pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pool.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        pool.queueFamilyIndex = queueFamily_;
        if (const Result<void> created =
                check(api_->vkCreateCommandPool(device_, &pool, nullptr, &frame.commandPool),
                      "vkCreateCommandPool");
            !created) {
            return created;
        }

        VkCommandBufferAllocateInfo allocate{};
        allocate.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocate.commandPool = frame.commandPool;
        allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocate.commandBufferCount = 1;
        if (const Result<void> allocated =
                check(api_->vkAllocateCommandBuffers(device_, &allocate, &frame.commandBuffer),
                      "vkAllocateCommandBuffers");
            !allocated) {
            return allocated;
        }

        VkSemaphoreCreateInfo semaphore{};
        semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        if (const Result<void> created = check(
                api_->vkCreateSemaphore(device_, &semaphore, nullptr, &frame.imageAvailable),
                "vkCreateSemaphore");
            !created) {
            return created;
        }
        if (const Result<void> created = check(
                api_->vkCreateSemaphore(device_, &semaphore, nullptr, &frame.renderFinished),
                "vkCreateSemaphore");
            !created) {
            return created;
        }

        VkFenceCreateInfo fence{};
        fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        if (const Result<void> created =
                check(api_->vkCreateFence(device_, &fence, nullptr, &frame.inFlight),
                      "vkCreateFence");
            !created) {
            return created;
        }
    }
    return {};
}

} // namespace jewel::render::vulkan
