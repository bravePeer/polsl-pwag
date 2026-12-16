#pragma once
#include <vulkan/vulkan_raii.hpp>
#include <cassert>
#include <cstring>
#include "engine/gpu_buffer.hpp"
#include "engine/ubo.hpp"
#include "engine/gpu_allocator.hpp"
#include "engine/vulkan_device.hpp"
#include "engine/config.hpp"
#include <span>

enum class GpuStorageType
{
    // Uniform Buffer
    Uniform,
    // Storage Buffer
    Storage
};

template<typename T, GpuStorageType StorageType>
class GpuStorage
{
public:
    explicit GpuStorage(VulkanDevice& vkDevice, GpuAllocator& gpuAllocator)
    : vkDevice(vkDevice), gpuAllocator(gpuAllocator)
    { }

    void create(std::size_t count)
    {
        assert(count > 0);

        slotCount = count;
        if constexpr(StorageType == GpuStorageType::Uniform)
        {
            stride = alignedData(sizeof(T));
            frameSize = stride * slotCount;
        }
        else
        {
            stride = sizeof(T);
            frameSize = alignedData(stride * slotCount);
        }
        
        gpuAllocator.createBuffer(
            buffer,
            frameSize * kMaxFramesInFlight,
            getUsageFlagBits(), 
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        );
    }

    uint32_t offset(uint32_t frame, uint32_t obj) const 
    {
        return static_cast<uint32_t>(frame * frameSize + obj * stride);
    }

    void write(uint32_t frame, uint32_t obj, const T& data)
    {
        assert(obj < slotCount);
        std::memcpy(static_cast<uint8_t*>(buffer.mapped) + offset(frame, obj), &data, sizeof(data));
    }

    void write(uint32_t frame, uint32_t startObj, const std::span<const T> data) 
        requires(StorageType == GpuStorageType::Storage)
    {
        assert(startObj + data.size() <= slotCount);
        std::memcpy(static_cast<uint8_t*>(buffer.mapped) + offset(frame, startObj), data.data(), sizeof(T) * data.size());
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
    std::size_t frameSize = 0;

    std::size_t alignedData(std::size_t dataSize) const
    {
        std::size_t align = getLimit();
        return (dataSize + align - 1) & ~(align - 1);
    }

    constexpr vk::BufferUsageFlagBits getUsageFlagBits()
    {
        if constexpr(StorageType == GpuStorageType::Uniform)
        {
            return vk::BufferUsageFlagBits::eUniformBuffer;
        }
        else
        {
            return vk::BufferUsageFlagBits::eStorageBuffer;
        }
    }

    std::size_t getLimit() const
    {
        if constexpr(StorageType == GpuStorageType::Uniform)
        {
            return vkDevice.getPhysicalDevice().getProperties().limits.minUniformBufferOffsetAlignment;
        }
        else
        {
            return vkDevice.getPhysicalDevice().getProperties().limits.minStorageBufferOffsetAlignment;
        }
    }
};

template<typename T>
using GpuUniformStorage = GpuStorage<T, GpuStorageType::Uniform>;

template<typename T>
using GpuShaderStorage = GpuStorage<T, GpuStorageType::Storage>;
