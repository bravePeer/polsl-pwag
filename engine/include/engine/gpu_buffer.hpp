#pragma once
#include <vulkan/vulkan_raii.hpp>
#include <cstdint>

struct GpuBuffer
{
    vk::raii::DeviceMemory bufferMemory = nullptr;
    vk::raii::Buffer buffer = nullptr;
    vk::DeviceSize offset = 0;
    uint32_t count = 0;
    void* mapped = nullptr;
    std::size_t size;
    std::size_t stride;
};

struct GpuImage
{
    vk::raii::DeviceMemory imageMemory = nullptr;
    vk::raii::Image image = nullptr;
    vk::raii::ImageView imageView = nullptr;
};