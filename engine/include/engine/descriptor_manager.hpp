#pragma once
#include <vulkan/vulkan_raii.hpp>
#include "gpu_buffer.hpp"
#include "ubo.hpp"
#include "engine/vulkan_device.hpp"


/// @todo Maybe will be use DescriptorPoolCapacity
struct DescriptorPoolCapacity
{
    // uint32_t 
};

class DescriptorManager
{
public:
    explicit DescriptorManager(VulkanDevice& vkDevice)
    : vkDevice(vkDevice)
    { }

    void createDescriptorSetLayout()
    {
        std::array<vk::DescriptorSetLayoutBinding, 2> uboBinding = {{
            {
                .binding = 0, 
                .descriptorType = vk::DescriptorType::eUniformBufferDynamic, 
                .descriptorCount = 1,
                .stageFlags = vk::ShaderStageFlagBits::eVertex    
            },
            {
                .binding = 1,
                .descriptorType = vk::DescriptorType::eStorageBuffer,
                .descriptorCount = 1,
                .stageFlags = vk::ShaderStageFlagBits::eFragment
            }
        }};
        vk::DescriptorSetLayoutCreateInfo uboLayoutInfo{
            .bindingCount = static_cast<uint32_t>(uboBinding.size()),
            .pBindings = uboBinding.data()
        };
        uboDescriptorSetLayout = vk::raii::DescriptorSetLayout(vkDevice.getDevice(), uboLayoutInfo);

        std::array<vk::DescriptorSetLayoutBinding, 1> texturesBinding = {{
            {
                .binding = 0, 
                .descriptorType = vk::DescriptorType::eCombinedImageSampler, 
                .descriptorCount = 1,
                .stageFlags = vk::ShaderStageFlagBits::eFragment
            }
        }};
        vk::DescriptorSetLayoutCreateInfo textureLayoutInfo{
            .bindingCount = static_cast<uint32_t>(texturesBinding.size()),
            .pBindings = texturesBinding.data()
        };
        textureDescriptorSetLayout = vk::raii::DescriptorSetLayout(vkDevice.getDevice(), textureLayoutInfo);
    }

    void createDescriptorPool(uint32_t textureViewsCount)
    {
        std::array<vk::DescriptorPoolSize, 3> poolSize = {{
            {
                .type = vk::DescriptorType::eUniformBufferDynamic,  
                .descriptorCount = 1
            },
            {
                .type = vk::DescriptorType::eStorageBuffer,
                .descriptorCount = 1
            },
            {
                .type = vk::DescriptorType::eCombinedImageSampler,
                .descriptorCount = std::max(textureViewsCount, 1u)
            }
        }};
        vk::DescriptorPoolCreateInfo poolInfo{ 
            .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet, 
            .maxSets = 1 /* ubo set */ + textureViewsCount /* texture sets */,
            .poolSizeCount = static_cast<uint32_t>(poolSize.size()),
            .pPoolSizes = poolSize.data()
        };
        descriptorPool = vk::raii::DescriptorPool(vkDevice.getDevice(), poolInfo);
    }

    void createDescriptorSet(const GpuBuffer& buffer, const GpuBuffer& materialBuffer, const std::vector<GpuImage>& images, const vk::raii::Sampler& sampler)
    {
        createDescriptorSetLayout();
        createDescriptorPool(static_cast<uint32_t>(images.size()));
        allocateUboSet(buffer, materialBuffer);
        allocateTextureSets(images, sampler);
        setLayouts = {uboDescriptorSetLayout, textureDescriptorSetLayout};
    }

    vk::raii::DescriptorSet& getUboDescriptorSets()
    {
        return uboDescriptorSet;
    }

    const std::array<vk::DescriptorSetLayout, 2>& getDescriptorSetLayouts() const
    {
        return setLayouts;
    }

    vk::raii::DescriptorSet& getTextureDescriptorSets(uint32_t index)
    {
        return textureDescriptorSets[index];
    }

private:
    VulkanDevice& vkDevice;
    vk::raii::DescriptorSetLayout uboDescriptorSetLayout = nullptr;
    vk::raii::DescriptorSetLayout textureDescriptorSetLayout = nullptr;
    vk::raii::DescriptorPool descriptorPool = nullptr;
    /// @todo Temporary here
    vk::raii::DescriptorSet uboDescriptorSet = nullptr;
    std::vector<vk::raii::DescriptorSet> textureDescriptorSets;
    std::array<vk::DescriptorSetLayout, 2> setLayouts{};

    void allocateUboSet(const GpuBuffer& buffer, const GpuBuffer& materialBuffer)
    {
        vk::DescriptorSetAllocateInfo allocInfo{
            .descriptorPool = *descriptorPool,
            .descriptorSetCount = 1,
            .pSetLayouts = &(*uboDescriptorSetLayout)
        };

        uboDescriptorSet = std::move(vkDevice.getDevice().allocateDescriptorSets(allocInfo).front());
        vk::DescriptorBufferInfo bufferInfo{
            .buffer = buffer.buffer, 
            .offset = 0, 
            .range = sizeof(UniformBufferObject)
        };

        vk::WriteDescriptorSet descriptorWrite = {
            .dstSet          = *uboDescriptorSet,
            .dstBinding      = 0,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType  = vk::DescriptorType::eUniformBufferDynamic,
            .pBufferInfo     = &bufferInfo
        };

        vk::DescriptorBufferInfo materialBufferInfo{
            .buffer = materialBuffer.buffer, 
            .offset = 0, 
            .range = materialBuffer.size
        };

        vk::WriteDescriptorSet materialDescriptorWrite = {
            .dstSet          = *uboDescriptorSet,
            .dstBinding      = 1,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType  = vk::DescriptorType::eStorageBuffer,
            .pBufferInfo     = &materialBufferInfo
        };

        vkDevice.getDevice().updateDescriptorSets({descriptorWrite, materialDescriptorWrite}, {});
    }

    void allocateTextureSets(const std::vector<GpuImage>& images, const vk::raii::Sampler& sampler)
    {
        if(images.empty())
        {
            return;
        }
        const auto texturesCount = static_cast<uint32_t>(images.size());

        std::vector<vk::DescriptorSetLayout> layouts(texturesCount, *textureDescriptorSetLayout);

        vk::DescriptorSetAllocateInfo allocInfo{
            .descriptorPool = *descriptorPool,
            .descriptorSetCount = texturesCount,
            .pSetLayouts = layouts.data()
        };
        textureDescriptorSets = vkDevice.getDevice().allocateDescriptorSets(allocInfo);

        std::vector<vk::DescriptorImageInfo> imageInfos;
        std::vector<vk::WriteDescriptorSet> descriptorWrites;
        imageInfos.reserve(texturesCount);
        descriptorWrites.reserve(texturesCount);

        for(uint32_t i = 0; i < texturesCount; i++)
        {
            imageInfos.push_back({
                .sampler = *sampler,
                .imageView = *images[i].imageView,
                .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal
            });

            descriptorWrites.push_back({
                .dstSet          = *textureDescriptorSets[i],
                .dstBinding      = 0,
                .dstArrayElement = 0,
                .descriptorCount = 1,
                .descriptorType  = vk::DescriptorType::eCombinedImageSampler,
                .pImageInfo      = &imageInfos.back()

            });
        }
        
        vkDevice.getDevice().updateDescriptorSets(descriptorWrites, {});
    }
};