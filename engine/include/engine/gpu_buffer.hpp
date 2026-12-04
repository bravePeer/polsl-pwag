#pragma once
#include <vulkan/vulkan_raii.hpp>
#include <cstdint>

struct GpuBuffer
{
    vk::raii::DeviceMemory bufferMemory = nullptr;
    vk::raii::Buffer buffer = nullptr;
    vk::DeviceSize offset = 0;
    std::size_t size = 0;
    void* mapped = nullptr;
};

struct GpuImage
{
    vk::raii::DeviceMemory imageMemory = nullptr;
    vk::raii::Image image = nullptr;
    vk::raii::ImageView imageView = nullptr;
    vk::Format format = vk::Format::eUndefined;
    vk::Extent2D extent{};
};