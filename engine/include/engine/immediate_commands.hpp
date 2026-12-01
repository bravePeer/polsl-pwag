#pragma once
#include <vulkan/vulkan_raii.hpp>
#include "engine/context.hpp"
#include "engine/gpu_buffer.hpp"

class ImmediateCommands
{
public:
    explicit ImmediateCommands(VulkanContext vkContext)
    : vkContext(vkContext)
    { }

    vk::raii::CommandBuffer beginSingleTimeCommands()
    {
        auto& commandPool = vkContext.commandPool;
        auto& device = vkContext.device;

        vk::CommandBufferAllocateInfo allocInfo = {
            .commandPool = commandPool, 
            .level = vk::CommandBufferLevel::ePrimary, 
            .commandBufferCount = 1
        };
        vk::raii::CommandBuffer commandBuffer = std::move(vk::raii::CommandBuffers(device, allocInfo).front());

        vk::CommandBufferBeginInfo beginInfo{.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit};
        commandBuffer.begin(beginInfo);

        return commandBuffer;
    }

    void endSingleTimeCommands(vk::raii::CommandBuffer&& commandBuffer)
    {
        auto& queue = vkContext.queue;

        commandBuffer.end();

        vk::SubmitInfo submitInfo{.commandBufferCount = 1, .pCommandBuffers = &*commandBuffer};
        queue.submit(submitInfo, nullptr);
        queue.waitIdle();
    }

    /// @brief 
    /// @details Example:
    /// immediate.submit([&](const vk::raii::CommandBuffer& cmd) {
    ///     vk_utils::transitionImageLayout(cmd, *gpuImage.image, vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal);
    ///     vk_utils::copyBufferToImage(cmd, *staging.buffer, *gpuImage.image, w, h);
    ///     vk_utils::transitionImageLayout(cmd, *gpuImage.image, vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eShaderReadOnlyOptimal);
    /// });
    /// @tparam F 
    /// @param func 
    template<typename F>
    void singleTimeCommands(F&& func)
    {
        auto cmd = beginSingleTimeCommands();
        func(cmd);
        endSingleTimeCommands(std::move(cmd));
    }

    void transitionImageLayout(vk::raii::CommandBuffer &commandBuffer, const vk::raii::Image &image, vk::ImageLayout oldLayout, vk::ImageLayout newLayout)
    {
        vk::ImageMemoryBarrier barrier = {
            .oldLayout = oldLayout,
            .newLayout           = newLayout,
            .srcQueueFamilyIndex = vk::QueueFamilyIgnored,
            .dstQueueFamilyIndex = vk::QueueFamilyIgnored,
            .image               = image,
            .subresourceRange    = {
                .aspectMask = vk::ImageAspectFlagBits::eColor, 
                .levelCount = 1, 
                .layerCount = 1
            }
        };
        
        vk::PipelineStageFlags sourceStage;
        vk::PipelineStageFlags destinationStage;

        if (oldLayout == vk::ImageLayout::eUndefined && newLayout == vk::ImageLayout::eTransferDstOptimal)
        {
            barrier.srcAccessMask = {};
            barrier.dstAccessMask = vk::AccessFlagBits::eTransferWrite;

            sourceStage      = vk::PipelineStageFlagBits::eTopOfPipe;
            destinationStage = vk::PipelineStageFlagBits::eTransfer;
        }
        else if (oldLayout == vk::ImageLayout::eTransferDstOptimal && newLayout == vk::ImageLayout::eShaderReadOnlyOptimal)
        {
            barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
            barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;

            sourceStage      = vk::PipelineStageFlagBits::eTransfer;
            destinationStage = vk::PipelineStageFlagBits::eFragmentShader;
        }
        else
        {
            throw std::invalid_argument("unsupported layout transition!");
        }

        commandBuffer.pipelineBarrier(sourceStage, destinationStage, {}, {}, {}, barrier);
    }

private:
    VulkanContext vkContext;

};