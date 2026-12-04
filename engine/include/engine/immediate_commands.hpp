#pragma once
#include <vulkan/vulkan_raii.hpp>
#include "engine/gpu_buffer.hpp"
#include "engine/vulkan_device.hpp"

class ImmediateCommands
{
public:
    explicit ImmediateCommands(VulkanDevice& vkDevice)
    : vkDevice(vkDevice)
    { }

    vk::raii::CommandBuffer beginSingleTimeCommands()
    {
        auto& commandPool = vkDevice.getCommandPool();
        auto& device = vkDevice.getDevice();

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
        commandBuffer.end();
        
        auto& queue = vkDevice.getQueue();
        vk::SubmitInfo submitInfo{
            .commandBufferCount = 1, 
            .pCommandBuffers = &*commandBuffer
        };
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

    void transitionImageLayout(vk::raii::CommandBuffer& commandBuffer, const vk::raii::Image &image, vk::ImageLayout oldLayout, vk::ImageLayout newLayout)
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

    void transitionImageLayout(
        vk::raii::CommandBuffer& commandBuffer,
	    vk::Image               image,
	    vk::ImageLayout         oldLayout,
	    vk::ImageLayout         newLayout,
	    vk::AccessFlags2        srcAccessMask,
	    vk::AccessFlags2        dstAccessMask,
	    vk::PipelineStageFlags2 srcStageMask,
	    vk::PipelineStageFlags2 dstStageMask,
        vk::ImageAspectFlags imageAspectFlags
    )
    {
        vk::ImageMemoryBarrier2 barrier = {
            .srcStageMask        = srcStageMask,
            .srcAccessMask       = srcAccessMask,
            .dstStageMask        = dstStageMask,
            .dstAccessMask       = dstAccessMask,
            .oldLayout           = oldLayout,
            .newLayout           = newLayout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image               = image,
            .subresourceRange    = {
                .aspectMask     = imageAspectFlags,
                .baseMipLevel   = 0,
                .levelCount     = 1,
                .baseArrayLayer = 0,
                .layerCount     = 1
            }
        };
        vk::DependencyInfo dependencyInfo = {
            .dependencyFlags         = {},
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers    = &barrier
        };
        commandBuffer.pipelineBarrier2(dependencyInfo);
    }

    vk::raii::ImageView createImageView(const vk::Image& image, const vk::Format format, const vk::ImageAspectFlagBits aspectMask)
    {
        vk::ImageViewCreateInfo imageViewInfo = {
            .image = image,
            .viewType = vk::ImageViewType::e2D,
            .format = format,
            .subresourceRange = {
                .aspectMask = aspectMask,
                .baseMipLevel = 0,
                .levelCount = 1,
                .baseArrayLayer = 0,
                .layerCount = 1
            }
        };

        return vk::raii::ImageView(vkDevice.getDevice(), imageViewInfo);
    }

    vk::Format findSupportedFormat(const std::vector<vk::Format>& candidates, vk::ImageTiling tiling, vk::FormatFeatureFlags features)
    {
        for(const auto format : candidates)
        {
            vk::FormatProperties formatProperties = vkDevice.getPhysicalDevice().getFormatProperties(format);
            if(((tiling == vk::ImageTiling::eLinear) && ((formatProperties.linearTilingFeatures & features) == features))
                || ((tiling == vk::ImageTiling::eOptimal) && ((formatProperties.optimalTilingFeatures & features) == features)))
            {
                return format;
            }
        }
        throw std::runtime_error("No format supported");
    }

private:
    VulkanDevice& vkDevice;
};