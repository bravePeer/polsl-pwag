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

    void createDescriptorSet(const GpuBuffer& frameBuffer, const GpuBuffer& lightBuffer, const GpuBuffer& materialBuffer, const GpuBuffer& modelBuffer, const std::vector<GpuImage>& images, const vk::raii::Sampler& sampler)
    {
        createDescriptorSetLayout();
        createDescriptorPool(static_cast<uint32_t>(images.size()));
        allocateUboSet(frameBuffer, lightBuffer, materialBuffer, modelBuffer);
        allocateTextureSets(images, sampler);
        setLayouts = {frameDescriptorSetLayout, textureDescriptorSetLayout, modelDescriptorSetLayout};
    }

    vk::raii::DescriptorSet& getUboFrameDescriptorSet()
    {
        return uboFrameDescriptorSet;
    }

    vk::raii::DescriptorSet& getUboModelDescriptorSet()
    {
        return uboModelDescriptorSet;
    }

    const std::array<vk::DescriptorSetLayout, 3>& getDescriptorSetLayouts() const
    {
        return setLayouts;
    }

    vk::raii::DescriptorSet& getTextureDescriptorSets(uint32_t index)
    {
        return textureDescriptorSets[index];
    }

private:
    VulkanDevice& vkDevice;
    vk::raii::DescriptorSetLayout frameDescriptorSetLayout = nullptr;
    vk::raii::DescriptorSetLayout textureDescriptorSetLayout = nullptr;
    vk::raii::DescriptorSetLayout modelDescriptorSetLayout = nullptr;
    vk::raii::DescriptorPool descriptorPool = nullptr;
    vk::raii::DescriptorSet uboFrameDescriptorSet = nullptr;
    vk::raii::DescriptorSet uboModelDescriptorSet = nullptr;

    std::vector<vk::raii::DescriptorSet> textureDescriptorSets;
    std::array<vk::DescriptorSetLayout, 3> setLayouts{};

    void createDescriptorSetLayout()
    {
        /// Frame, set 0
        std::array<vk::DescriptorSetLayoutBinding, 3> frameBindings = {{
            { /* FrameUbo */
                .binding = 0,
                .descriptorType = vk::DescriptorType::eUniformBufferDynamic, 
                .descriptorCount = 1,
                .stageFlags = vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment
            },
            {  /* MaterialUbo */
                .binding = 1,
                .descriptorType = vk::DescriptorType::eStorageBuffer,
                .descriptorCount = 1,
                .stageFlags = vk::ShaderStageFlagBits::eFragment
            },
            { /* LightUbo */
                .binding = 2,
                .descriptorType = vk::DescriptorType::eStorageBufferDynamic,
                .descriptorCount = 1,
                .stageFlags = vk::ShaderStageFlagBits::eFragment
            }
        }};
        vk::DescriptorSetLayoutCreateInfo frameLayoutInfo{
            .bindingCount = static_cast<uint32_t>(frameBindings.size()),
            .pBindings = frameBindings.data()
        };
        frameDescriptorSetLayout = vk::raii::DescriptorSetLayout(vkDevice.getDevice(), frameLayoutInfo);

        /// Texture, set 1
        std::array<vk::DescriptorSetLayoutBinding, 1> texturesBindings = {{
            { /* TextureSampler */
                .binding = 0, 
                .descriptorType = vk::DescriptorType::eCombinedImageSampler, 
                .descriptorCount = 1,
                .stageFlags = vk::ShaderStageFlagBits::eFragment
            }
        }};
        vk::DescriptorSetLayoutCreateInfo textureLayoutInfo{
            .bindingCount = static_cast<uint32_t>(texturesBindings.size()),
            .pBindings = texturesBindings.data()
        };
        textureDescriptorSetLayout = vk::raii::DescriptorSetLayout(vkDevice.getDevice(), textureLayoutInfo);
    
        /// Model, set 2
        std::array<vk::DescriptorSetLayoutBinding, 1> modelBindings = {{
            {
                .binding = 0,
                .descriptorType = vk::DescriptorType::eUniformBufferDynamic,
                .descriptorCount = 1,
                .stageFlags = vk::ShaderStageFlagBits::eVertex
            }
        }};
        vk::DescriptorSetLayoutCreateInfo modelLayoutInfo{
            .bindingCount = static_cast<uint32_t>(modelBindings.size()),
            .pBindings = modelBindings.data()
        };
        modelDescriptorSetLayout = vk::raii::DescriptorSetLayout(vkDevice.getDevice(), modelLayoutInfo);
    }

    void createDescriptorPool(uint32_t textureViewsCount)
    {
        std::array<vk::DescriptorPoolSize, 4> poolSize = {{
            { /* UboFrame + UboModel */
                .type = vk::DescriptorType::eUniformBufferDynamic,  
                .descriptorCount = 2
            },
            { /* UboMaterial */
                .type = vk::DescriptorType::eStorageBuffer,
                .descriptorCount = 1
            },
            { /* UboLight */
                .type = vk::DescriptorType::eStorageBufferDynamic,
                .descriptorCount = 1
            },
            { /* Texture */
                .type = vk::DescriptorType::eCombinedImageSampler,
                .descriptorCount = std::max(textureViewsCount, 1u)
            }
        }};
        vk::DescriptorPoolCreateInfo poolInfo{ 
            .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet, 
            .maxSets = 1 /* frame set */ + textureViewsCount /* texture sets */ + 1 /* model set */,
            .poolSizeCount = static_cast<uint32_t>(poolSize.size()),
            .pPoolSizes = poolSize.data()
        };
        descriptorPool = vk::raii::DescriptorPool(vkDevice.getDevice(), poolInfo);
    }

    void allocateUboSet(const GpuBuffer& frameBuffer, const GpuBuffer& lightBuffer, const GpuBuffer& materialBuffer, const GpuBuffer& modelBuffer)
    {
        std::array<const vk::DescriptorSetLayout, 2> uboSetLayouts{
            (*frameDescriptorSetLayout),
            (*modelDescriptorSetLayout)
        };

        vk::DescriptorSetAllocateInfo allocInfo{
            .descriptorPool = *descriptorPool,
            .descriptorSetCount = static_cast<uint32_t>(uboSetLayouts.size()),
            .pSetLayouts = uboSetLayouts.data()
        };
        auto uboDescriptorSets = vkDevice.getDevice().allocateDescriptorSets(allocInfo);
        uboFrameDescriptorSet = std::move(uboDescriptorSets[0]);
        uboModelDescriptorSet = std::move(uboDescriptorSets[1]);

        vk::DescriptorBufferInfo frameBufferInfo{
            .buffer = frameBuffer.buffer, 
            .offset = 0, 
            .range = sizeof(UboFrame)
        };
        vk::WriteDescriptorSet frameDescriptorWrite{
            .dstSet          = uboFrameDescriptorSet,
            .dstBinding      = 0,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType  = vk::DescriptorType::eUniformBufferDynamic,
            .pBufferInfo     = &frameBufferInfo
        };

        vk::DescriptorBufferInfo materialBufferInfo{
            .buffer = materialBuffer.buffer,
            .offset = 0, 
            .range = materialBuffer.size
        };
        vk::WriteDescriptorSet materialDescriptorWrite{
            .dstSet          = uboFrameDescriptorSet,
            .dstBinding      = 1,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType  = vk::DescriptorType::eStorageBuffer,
            .pBufferInfo     = &materialBufferInfo
        };

        vk::DescriptorBufferInfo lightBufferInfo{
            .buffer = lightBuffer.buffer,
            .offset = 0, 
            .range = sizeof(UboLight) * kMaxLights
        };
        vk::WriteDescriptorSet lightDescriptorWrite{
            .dstSet          = uboFrameDescriptorSet,
            .dstBinding      = 2,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType  = vk::DescriptorType::eStorageBufferDynamic,
            .pBufferInfo     = &lightBufferInfo
        };

        vk::DescriptorBufferInfo modelBufferInfo{
            .buffer = modelBuffer.buffer,
            .offset = 0,
            .range = sizeof(UboModel)
        };
        vk::WriteDescriptorSet modelDescriptorWrite{
            .dstSet = uboModelDescriptorSet,
            .dstBinding      = 0,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType  = vk::DescriptorType::eUniformBufferDynamic,
            .pBufferInfo     = &modelBufferInfo
        };

        vkDevice.getDevice().updateDescriptorSets({
            frameDescriptorWrite, 
            materialDescriptorWrite,
            lightDescriptorWrite,
            modelDescriptorWrite
        }, {});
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