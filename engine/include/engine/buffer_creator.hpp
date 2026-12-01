#pragma once 
#include <vulkan/vulkan_raii.hpp>
#include <glm/glm.hpp>
#include <vector>
#include "engine/gpu_buffer.hpp"
#include "engine/ubo.hpp"
#include "resource/resource.hpp"
#include "component/entity.hpp"
#include "component/component_mesh_renderer.hpp"
#include "component/component_transform.hpp"
#include <algorithm>
#include "engine/gpu_allocator.hpp"
#include "engine/vulkan_device.hpp"

/// @brief Create VMA (Vulkan Memory Allocator)
class BufferCreator
{
public:
    explicit BufferCreator(VulkanDevice& vkDevice, GpuAllocator& allocar)
    : vkDevice(vkDevice), gpuAllocator(allocar)
    { }

    void addToGenerate()
    {
        /// @todo Finish implementation    
    }
    
    void addToGenerate(std::vector<std::unique_ptr<Entity>>& entities)
    {
        size_t i = 0;
        for(const auto& entity : entities)
        {
            auto mesh = entity->getComponent<ComponentMeshRenderer>();
            auto transform = entity->getComponent<ComponentTransform>();
            if(mesh && transform)
            {
                ObjSomeStruct tmp = {
                    .mesh = mesh,
                    .transform = transform,
                    .index = i
                };
                components.push_back(tmp);
                i++;
            }
        }
    }

    void setImageSampler(vk::raii::Sampler* sampler)
    {
        textureSampler = sampler;
    }

    void setTextureImage(const std::vector<GpuImage>& gpuImages)
    {
        for(auto& gpuImage : gpuImages)
        {
            textureViews.push_back(&gpuImage.imageView);
        }
        // textureView = imageView;
    }

    void createDescriptorSetLayout()
    {
        std::array<vk::DescriptorSetLayoutBinding, 1> uboBinding = {{
            {
                .binding = 0, 
                .descriptorType = vk::DescriptorType::eUniformBufferDynamic, 
                .descriptorCount = 1,
                .stageFlags = vk::ShaderStageFlagBits::eVertex    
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

    void createDescriptorPool()
    {
        std::array<vk::DescriptorPoolSize, 2> poolSize = {{
            {
                .type = vk::DescriptorType::eUniformBufferDynamic,  
                .descriptorCount = 1 /// @todo Add max frame in flight
            },
            {
                .type = vk::DescriptorType::eCombinedImageSampler,
                .descriptorCount = std::max(static_cast<uint32_t>(textureViews.size()), 1u) /// @todo Add max frame in flight
            }
        }};
        vk::DescriptorPoolCreateInfo poolInfo{ 
            .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet, 
            .maxSets = 1 /* ubo set */ + static_cast<uint32_t>(textureViews.size()) /* texture sets */,  /// @todo Add max frame in flight
            .poolSizeCount = static_cast<uint32_t>(poolSize.size()),
            .pPoolSizes = poolSize.data()
        };
        descriptorPool = vk::raii::DescriptorPool(vkDevice.getDevice(), poolInfo);
    }

    void allocateUboSet()
    {
        vk::DescriptorSetAllocateInfo allocInfo{
            .descriptorPool = *descriptorPool,
            .descriptorSetCount = 1,
            .pSetLayouts = &(*uboDescriptorSetLayout)
        };

        /// @todo Add frames in flight
        uboDescriptorSet = std::move(vkDevice.getDevice().allocateDescriptorSets(allocInfo).front());
        vk::DescriptorBufferInfo bufferInfo{
            .buffer = gpuBufferModel.buffer, 
            .offset = 0, 
            .range = sizeof(UniformBufferObject)
        };

        vk::WriteDescriptorSet descriptorWrite = {
            .dstSet          = *uboDescriptorSet, /// @todo Change to frames in flight
            .dstBinding      = 0,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType  = vk::DescriptorType::eUniformBufferDynamic,
            .pBufferInfo     = &bufferInfo
        };

        vkDevice.getDevice().updateDescriptorSets(descriptorWrite, {});
    }

    /// @todo Add frames in flight
    void allocateTextureSets()
    {
        if(textureViews.empty())
        {
            return;
        }
        const auto texturesCount = static_cast<uint32_t>(textureViews.size());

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
                .sampler = *textureSampler,
                .imageView = *textureViews[i],
                .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal
            });

            descriptorWrites.push_back({
                .dstSet          = *textureDescriptorSets[i], /// @todo Change to frames in flight
                .dstBinding      = 0,
                .dstArrayElement = 0,
                .descriptorCount = 1,
                .descriptorType  = vk::DescriptorType::eCombinedImageSampler,
                .pImageInfo      = &imageInfos.back()

            });
        }
        
        vkDevice.getDevice().updateDescriptorSets(descriptorWrites, {});
    }

    void createDescriptorSet()
    {
        createDescriptorSetLayout();
        createDescriptorPool();
        allocateUboSet();
        allocateTextureSets();
        setLayouts = {uboDescriptorSetLayout, textureDescriptorSetLayout};
    }

    std::size_t alignedData(std::size_t dataSize)
    {
        std::size_t align = vkDevice.getPhysicalDevice().getProperties().limits.minUniformBufferOffsetAlignment;
        return (dataSize + align - 1) & ~(align - 1);
    }

    void createBuffers()
    {
        // create vertex buffers for all meshes
        // create indicies buffers for all meshes
        // create UBOs for all entities

        gpuBufferModel.stride = alignedData(sizeof(UniformBufferObject));
        gpuBufferModel.size = gpuBufferModel.stride * components.size() * kMaxFramesInFlight;
        gpuAllocator.createBuffer(
            gpuBufferModel,
            vk::BufferUsageFlagBits::eUniformBuffer, 
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        );

        // gpuBufferMaterial.stride = alignedData(sizeof(UboMaterial));
        // gpuBufferMaterial.size = gpuBufferMaterial.stride * materialsCount;
        // createBuffer(
        //     gpuBufferMaterial,
        //     vk::BufferUsageFlagBits::eUniformBuffer, 
        //     vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        // );
    }

    uint32_t offset(uint32_t frame, uint32_t obj) const 
    {
        return static_cast<uint32_t>((frame * components.size() + obj) * gpuBufferModel.stride);
    }

    void update(uint32_t frame, uint32_t obj, const UniformBufferObject& data) 
    {
        std::memcpy(static_cast<uint8_t*>(gpuBufferModel.mapped) + offset(frame, obj), &data, sizeof(data));
    }

    void set(const glm::mat4& tview, const glm::mat4& tproj)
    {
        view = tview;
        proj = tproj;
    }

    void updateUbo(uint32_t frame)
    {
        for(size_t i = 0; i < components.size(); i++)
        {
            UniformBufferObject ubo = {
                .model = components[i].transform->getTransform(),
                .view = view,
                .proj = proj
            };
            update(frame, i, ubo);
        }
    }

    size_t getSize()
    {
        return components.size();
    }

    vk::raii::DescriptorSet& getUboDescriptorSets()
    {
        return uboDescriptorSet;
    }

    vk::raii::DescriptorSet& getTextureDescriptorSets(uint32_t index)
    {
        return textureDescriptorSets[index];
    }

    const std::array<vk::DescriptorSetLayout, 2>& getDescriptorSetLayouts() const
    {
        return setLayouts;
    }

    void bindUboOffsets()
    {
        for(size_t i = 0; i < components.size(); i++)
        {
            components[i].mesh->setOffests(i * gpuBufferModel.stride * kMaxFramesInFlight);
        }
    }
private:
    VulkanDevice& vkDevice;
    vk::raii::Sampler* textureSampler = nullptr;
    GpuAllocator& gpuAllocator;

    struct ObjSomeStruct
    {
        ComponentMeshRenderer* mesh;
        ComponentTransform* transform;
        size_t index;
    };

    std::vector<ObjSomeStruct> components;

    // size_t stride;
    vk::raii::DescriptorSetLayout uboDescriptorSetLayout = nullptr;
    vk::raii::DescriptorSetLayout textureDescriptorSetLayout = nullptr;
    vk::raii::DescriptorPool descriptorPool = nullptr;
    GpuBuffer gpuBufferMaterial;
    GpuBuffer gpuBufferModel;

    glm::mat4 view;
    glm::mat4 proj;

    vk::raii::DescriptorSet uboDescriptorSet = nullptr;
    std::vector<vk::raii::DescriptorSet> textureDescriptorSets;

    std::vector<const vk::raii::ImageView*> textureViews;

    std::array<vk::DescriptorSetLayout, 2> setLayouts{};
};