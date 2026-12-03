#pragma once
#include <vulkan/vulkan_raii.hpp>
#include "engine/gpu_buffer.hpp"
#include "engine/vulkan_device.hpp"
#include "engine/gpu_allocator.hpp"
#include "engine/immediate_commands.hpp"

class DepthTarget
{
public:
    explicit DepthTarget(GpuAllocator& gpuAllocator, ImmediateCommands& immediateCommands)
    : gpuAllocator(gpuAllocator), immediateCommands(immediateCommands)
    {
        depthFormat = findDepthFormat();
    }

    void create(vk::Extent2D extent)
    {
        depthImage.imageView = nullptr;
        std::tie(depthImage.image, depthImage.imageMemory) = gpuAllocator.createImage(
            extent.width,
            extent.height,
            depthFormat,
            vk::ImageTiling::eOptimal,
            vk::ImageUsageFlagBits::eDepthStencilAttachment,
            vk::MemoryPropertyFlagBits::eDeviceLocal
        );

        depthImage.imageView = immediateCommands.createImageView(depthImage.image, depthFormat, vk::ImageAspectFlagBits::eDepth);
    }

    void recreate(vk::Extent2D extent)
    {
        create(extent);
    }
    
    vk::Image getImage() const
    {
        return depthImage.image;
    }

    const vk::raii::ImageView& getImageView() const
    {
        return depthImage.imageView;
    }

    vk::Format getFormat() const
    {
        return depthFormat;
    }

private:
    GpuAllocator& gpuAllocator;
    ImmediateCommands& immediateCommands;

    GpuImage depthImage;
    vk::Format depthFormat;

    vk::Format findDepthFormat()
    {   
        const std::vector<vk::Format> candidates = {
            vk::Format::eD32Sfloat, 
            vk::Format::eD32SfloatS8Uint, 
            vk::Format::eD24UnormS8Uint
        };
        return immediateCommands.findSupportedFormat(candidates, vk::ImageTiling::eOptimal, vk::FormatFeatureFlagBits::eDepthStencilAttachment);
    }
};