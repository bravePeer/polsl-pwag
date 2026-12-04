#pragma once
#include <vulkan/vulkan_raii.hpp>
#include "engine/gpu_buffer.hpp"
#include "engine/ubo.hpp"
#include "engine/gpu_allocator.hpp"
#include "engine/vulkan_device.hpp"
#include "engine/config.hpp"
#include <cstring>

template<typename T>
class UniformStorage
{
public:
    explicit UniformStorage(VulkanDevice& vkDevice, GpuAllocator& gpuAllocator)
    : vkDevice(vkDevice), gpuAllocator(gpuAllocator)
    { }

    void create(std::size_t count)
    {
        slotCount = count;
        stride = alignedData(sizeof(T));
        buffer.size = stride * slotCount * kMaxFramesInFlight;
        gpuAllocator.createBuffer(
            buffer,
            vk::BufferUsageFlagBits::eUniformBuffer, 
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        );
    }

    uint32_t offset(uint32_t frame, uint32_t obj) const 
    {
        return static_cast<uint32_t>((frame * slotCount + obj) * stride);
    }

    void write(uint32_t frame, uint32_t obj, const T& data) 
    {
        std::memcpy(static_cast<uint8_t*>(buffer.mapped) + offset(frame, obj), &data, sizeof(data));
    }

    const GpuBuffer& getBuffer() const
    {
        return buffer;
    }

private:
    VulkanDevice& vkDevice;
    GpuAllocator& gpuAllocator;
    GpuBuffer buffer;
    std::size_t stride = 0;
    std::size_t slotCount = 0; 

    std::size_t alignedData(std::size_t dataSize)
    {
        std::size_t align = vkDevice.getPhysicalDevice().getProperties().limits.minUniformBufferOffsetAlignment;
        return (dataSize + align - 1) & ~(align - 1);
    }
};