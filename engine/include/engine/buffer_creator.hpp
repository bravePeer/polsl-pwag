#pragma once 
#include <vulkan/vulkan_raii.hpp>
#include <glm/glm.hpp>
#include <vector>
#include "engine/context.hpp"
#include "engine/gpu_buffer.hpp"
#include "engine/ubo.hpp"
#include "resource/resource.hpp"
#include "component/entity.hpp"
#include "component/component_mesh_renderer.hpp"
#include "component/component_transform.hpp"
#include <algorithm>

/// @brief Create VMA (Vulkan Memory Allocator)
class BufferCreator
{
public:
    explicit BufferCreator(VulkanContext vkContext)
    : vkContext(vkContext)
    { }


    void addToGenerate()
    {
        /// @todo Finish implementation    
    }
    
    void addToGenerate(std::vector<std::unique_ptr<Entity>>& entities)
    {
        size_t i = 0;
        for(auto& entity : entities)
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

    GpuBuffer createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties)
    {
        vk::BufferCreateInfo bufferInfo{
            .size = size, 
            .usage = usage, 
            .sharingMode = vk::SharingMode::eExclusive
        };
        buffer.buffer = vk::raii::Buffer(vkContext.device, bufferInfo);

        vk::MemoryRequirements memRequirements = buffer.buffer.getMemoryRequirements();
        vk::MemoryAllocateInfo allocInfo{
            .allocationSize = memRequirements.size,
            .memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties)
        };
        buffer.bufferMemory = vk::raii::DeviceMemory(vkContext.device, allocInfo);
        buffer.buffer.bindMemory(*buffer.bufferMemory, 0);

        return std::move(buffer);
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
        uboDescriptorSetLayout = vk::raii::DescriptorSetLayout(vkContext.device, uboLayoutInfo);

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
        textureDescriptorSetLayout = vk::raii::DescriptorSetLayout(vkContext.device, textureLayoutInfo);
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
        descriptorPool = vk::raii::DescriptorPool(vkContext.device, poolInfo);
    }

    void allocateUboSet()
    {
        vk::DescriptorSetAllocateInfo allocInfo{
            .descriptorPool = *descriptorPool,
            .descriptorSetCount = 1,
            .pSetLayouts = &(*uboDescriptorSetLayout)
        };

        /// @todo Add frames in flight
        uboDescriptorSet = std::move(vkContext.device.allocateDescriptorSets(allocInfo).front());
        vk::DescriptorBufferInfo bufferInfo{
            .buffer = buffer.buffer, 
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

        vkContext.device.updateDescriptorSets(descriptorWrite, {});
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
        textureDescriptorSets = vkContext.device.allocateDescriptorSets(allocInfo);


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
        
        vkContext.device.updateDescriptorSets(descriptorWrites, {});
    }

    void createDescriptorSet()
    {
        createDescriptorSetLayout();
        createDescriptorPool();
        allocateUboSet();
        allocateTextureSets();
        setLayouts = {uboDescriptorSetLayout, textureDescriptorSetLayout};
    }

    void createBuffers()
    {
        // create vertex buffers for all meshes
        // create indicies buffers for all meshes
        // create UBOs for all entities

        size_t align = vkContext.physicalDevice.getProperties().limits.minUniformBufferOffsetAlignment;
        stride = (sizeof(UniformBufferObject) + align - 1) & ~(align - 1);
        size_t bufferSize = stride * components.size() * kMaxFramesInFlight;
        buffer = createBuffer(
            bufferSize, 
            vk::BufferUsageFlagBits::eUniformBuffer, 
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        );
        buffer.mapped = buffer.bufferMemory.mapMemory(0, bufferSize);
    }

    uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties)
    {
        vk::PhysicalDeviceMemoryProperties memProperties = vkContext.physicalDevice.getMemoryProperties();

        for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++)
        {
            if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties)
            {
                return i;
            }
        }

        throw std::runtime_error("Failed to find suitable memory type!");
    }

    uint32_t offset(uint32_t frame, uint32_t obj) const 
    {
        return static_cast<uint32_t>((frame * components.size() + obj) * stride);
    }

    void update(uint32_t frame, uint32_t obj, const UniformBufferObject& data) 
    {
        std::memcpy(static_cast<uint8_t*>(buffer.mapped) + offset(frame, obj), &data, sizeof(data));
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
            components[i].mesh->setOffests(i * stride * kMaxFramesInFlight);
        }
    }
private:
    vk::raii::Sampler* textureSampler = nullptr;

    struct ObjSomeStruct
    {
        ComponentMeshRenderer* mesh;
        ComponentTransform* transform;
        size_t index;
    };

    VulkanContext vkContext;
    std::vector<ObjSomeStruct> components;

    size_t stride;
    vk::raii::DescriptorSetLayout uboDescriptorSetLayout = nullptr;
    vk::raii::DescriptorSetLayout textureDescriptorSetLayout = nullptr;
    vk::raii::DescriptorPool descriptorPool = nullptr;
    GpuBuffer buffer;

    glm::mat4 view;
    glm::mat4 proj;

    vk::raii::DescriptorSet uboDescriptorSet = nullptr;
    std::vector<vk::raii::DescriptorSet> textureDescriptorSets;

    // const vk::raii::ImageView* textureView = nullptr;
    std::vector<const vk::raii::ImageView*> textureViews;

    std::array<vk::DescriptorSetLayout, 2> setLayouts{};


};