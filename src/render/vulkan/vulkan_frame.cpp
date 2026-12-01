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

Result<VkCommandBuffer> VulkanDevice::beginUtilityCommands() {
    if (device_ == VK_NULL_HANDLE) {
        return Error{ErrorCode::InvalidHandle, "no device for a one-shot submission"};
    }
    if (utilityPool_ == VK_NULL_HANDLE) {
        VkCommandPoolCreateInfo pool{};
        pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pool.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        pool.queueFamilyIndex = queueFamily_;
        if (const Result<void> created =
                check(api_->vkCreateCommandPool(device_, &pool, nullptr, &utilityPool_),
                      "vkCreateCommandPool");
            !created) {
            return created.error();
        }

        VkFenceCreateInfo fence{};
        fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        if (const Result<void> created =
                check(api_->vkCreateFence(device_, &fence, nullptr, &utilityFence_), "vkCreateFence");
            !created) {
            return created.error();
        }
    }

    if (const Result<void> reset =
            check(api_->vkResetCommandPool(device_, utilityPool_, 0), "vkResetCommandPool");
        !reset) {
        return reset.error();
    }

    VkCommandBufferAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocate.commandPool = utilityPool_;
    allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocate.commandBufferCount = 1;
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    if (const Result<void> allocated =
            check(api_->vkAllocateCommandBuffers(device_, &allocate, &commandBuffer),
                  "vkAllocateCommandBuffers");
        !allocated) {
        return allocated.error();
    }

    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (const Result<void> begun =
            check(api_->vkBeginCommandBuffer(commandBuffer, &begin), "vkBeginCommandBuffer");
        !begun) {
        return begun.error();
    }
    return commandBuffer;
}

Result<void> VulkanDevice::endUtilityCommands(VkCommandBuffer commandBuffer) {
    if (const Result<void> ended =
            check(api_->vkEndCommandBuffer(commandBuffer), "vkEndCommandBuffer");
        !ended) {
        return ended;
    }
    if (const Result<void> reset = check(api_->vkResetFences(device_, 1, &utilityFence_),
                                         "vkResetFences");
        !reset) {
        return reset;
    }

    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &commandBuffer;
    if (const Result<void> submitted =
            check(api_->vkQueueSubmit(queue_, 1, &submit, utilityFence_), "vkQueueSubmit");
        !submitted) {
        return submitted;
    }
    return check(api_->vkWaitForFences(device_, 1, &utilityFence_, VK_TRUE, UINT64_MAX),
                 "vkWaitForFences");
}

} // namespace jewel::render::vulkan
