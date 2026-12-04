#pragma once
#include <vulkan/vulkan_raii.hpp>
#include <array>
#include "engine/config.hpp"
#include "engine/vulkan_device.hpp"

struct FrameData
{
    vk::raii::CommandBuffer commandBuffer = nullptr;
    vk::raii::Fence drawFence = nullptr;
    vk::raii::Semaphore imageAvailable = nullptr;
};

class FrameSync
{
public:
    explicit FrameSync(VulkanDevice& vkDevice)
    : vkDevice(vkDevice)
    { 
        for(auto& frame : framesInFlight)
        {
            vk::CommandBufferAllocateInfo allocInfo{ 
                .commandPool = vkDevice.getCommandPool(), 
                .level = vk::CommandBufferLevel::ePrimary,
                .commandBufferCount = kMaxFramesInFlight
            };
            frame.commandBuffer = std::move(vk::raii::CommandBuffers(vkDevice.getDevice(), allocInfo).front());
            frame.imageAvailable = vk::raii::Semaphore(vkDevice.getDevice(), vk::SemaphoreCreateInfo());
            frame.drawFence = vk::raii::Fence(vkDevice.getDevice(), {.flags = vk::FenceCreateFlagBits::eSignaled});
        }
    }

    void advance()
    {
        currentFrame = (currentFrame + 1) % kMaxFramesInFlight;
    }

    FrameData& getCurrent()
    {
        return framesInFlight[currentFrame];
    }

    uint32_t getCurrentIndex() const
    {
        return currentFrame;
    }

private:
    VulkanDevice& vkDevice;
    std::array<FrameData, kMaxFramesInFlight> framesInFlight;
    uint32_t currentFrame = 0;
};