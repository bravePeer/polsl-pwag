#pragma once
#include <vulkan/vulkan_raii.hpp>
#include "engine/vulkan_device.hpp"

class GpuAllocator
{
public:
    explicit GpuAllocator(VulkanDevice& vkDevice)
    : vkDevice(vkDevice)
    { }

    /// @brief 
    /// @param [out] buffer
    /// @param [in] bufferSize 
    /// @param [in] usage 
    /// @param [in] properties 
    void createBuffer(GpuBuffer& buffer, std::size_t bufferSize, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties)
    {
        buffer.size = bufferSize;
        vk::BufferCreateInfo bufferInfo{
            .size = buffer.size, 
            .usage = usage, 
            .sharingMode = vk::SharingMode::eExclusive
        };
        buffer.buffer = vk::raii::Buffer(vkDevice.getDevice(), bufferInfo);

        vk::MemoryRequirements memRequirements = buffer.buffer.getMemoryRequirements();
        vk::MemoryAllocateInfo allocInfo{
            .allocationSize = memRequirements.size,
            .memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties)
        };
        buffer.bufferMemory = vk::raii::DeviceMemory(vkDevice.getDevice(), allocInfo);
        buffer.buffer.bindMemory(*buffer.bufferMemory, 0);
        buffer.mapped = buffer.bufferMemory.mapMemory(0, buffer.size);
    }

    GpuBuffer createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties)
    {
        const auto& device = vkDevice.getDevice();

        GpuBuffer buffer;

        vk::BufferCreateInfo bufferInfo{
            .size = size, 
            .usage = usage, 
            .sharingMode = vk::SharingMode::eExclusive
        };
        buffer.buffer = vk::raii::Buffer(device, bufferInfo);

        vk::MemoryRequirements memRequirements = buffer.buffer.getMemoryRequirements();
        vk::MemoryAllocateInfo allocInfo{
            .allocationSize = memRequirements.size,
            .memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties)
        };
        buffer.bufferMemory = vk::raii::DeviceMemory(device, allocInfo);
        buffer.buffer.bindMemory(*buffer.bufferMemory, 0);
        buffer.offset = 0;
        buffer.size = size;

        return buffer;
    }

    std::pair<vk::raii::Image, vk::raii::DeviceMemory> createImage(uint32_t width, uint32_t height, vk::Format format, vk::ImageTiling tiling, vk::ImageUsageFlags usage, vk::MemoryPropertyFlags properties)
    {
        const auto& device = vkDevice.getDevice();
        vk::ImageCreateInfo imageInfo = {
            .imageType = vk::ImageType::e2D,
            .format = format,
            .extent = {
                .width = width, 
                .height = height, 
                .depth = 1
            },
            .mipLevels = 1,
            .arrayLayers = 1,
            .samples = vk::SampleCountFlagBits::e1,
            .tiling = tiling,
            .usage = usage,
            .sharingMode = vk::SharingMode::eExclusive
        };

        vk::raii::Image image = vk::raii::Image(device, imageInfo);

        vk::MemoryRequirements memRequirements = image.getMemoryRequirements();
        vk::MemoryAllocateInfo allocInfo = {
            .allocationSize  = memRequirements.size,
            .memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties)
        };
        vk::raii::DeviceMemory imageMemory = vk::raii::DeviceMemory(device, allocInfo);
        image.bindMemory(imageMemory, 0);

        return {std::move(image), std::move(imageMemory)};
    }

private:
    VulkanDevice& vkDevice;

    uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties)
    {
        vk::PhysicalDeviceMemoryProperties memProperties = vkDevice.getPhysicalDevice().getMemoryProperties();

        for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++)
        {
            if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties)
            {
                return i;
            }
        }

        throw std::runtime_error("Failed to find suitable memory type!");
    }
};