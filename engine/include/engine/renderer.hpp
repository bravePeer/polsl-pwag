#pragma once
#include <vector>
#include "engine/buffer_creator.hpp"
#include "component/entity.hpp"
#include "component/component_mesh_renderer.hpp"
#include <vulkan/vulkan_raii.hpp>
#include "resource/resource_manager.hpp"
#include "engine/gpu_loader.hpp"
#include <algorithm>
#include "resource/resource_material.hpp"
#include "engine/vulkan_device.hpp"

class Renderer
{
public:
    Renderer(VulkanDevice& vkDevice, BufferCreator& buffCreator, GpuLoader& gpuLoader)
    : vkDevice(vkDevice), buffCreator(buffCreator), gpuLoader(gpuLoader)
    { }

    void setResourceManager(ResourceManager* rm)
    {
        resourceManager = rm;
    }
 
    // Most expensive, rare change
    // 1. pipeline / shader
    // 2. material / texture
    // 3. mesh
    // 4. object
    struct DrawItem
    {
        struct Object
        {
            uint32_t uboOffset;
            uint32_t indicesCount;
            uint32_t indexOffset;
            int32_t vertexOffset;
        };

        const ResourceMaterial* material = nullptr;
        const ResourceMesh* mesh = nullptr;
        Object obj;
    };

    void addEntities(const std::vector<Entity*>& entitiesToRender)
    {
        drawItems.clear();
        for(auto& entity : entitiesToRender)
        {
            const auto& meshRender = entity->getComponent<ComponentMeshRenderer>();
            const auto& [mesh, material] = meshRender->getMeshMaterial();
            const auto& meshLocation = mesh->getMeshLocation();


            drawItems.push_back({
                .material = material,
                .mesh = mesh,
                .obj = {
                    .uboOffset = meshRender->getUboOffests(),
                    .indicesCount = static_cast<uint32_t>(meshLocation.indicesCount),
                    .indexOffset = static_cast<uint32_t>(meshLocation.indexOffset),
                    .vertexOffset = static_cast<int32_t>(meshLocation.vertexOffset),
                }
            });
        }

        std::ranges::sort(drawItems, {}, [](const DrawItem& d) {
            return std::pair(d.material->getIndex(), d.obj.indexOffset);
        });
    }

    void renderMeshes(vk::raii::CommandBuffer& commandBuffer, vk::raii::PipelineLayout& pipelineLayout)
    {
        if(!resourceManager)
        {
            throw std::runtime_error("ResourceManager not set");
        }

        auto& veticesBuffer = gpuLoader.getVertexBuffer();
        auto& indicesBuffer = gpuLoader.getIndexBuffer();
        
        /// Load all verticies and indicies
        commandBuffer.bindVertexBuffers(0, *veticesBuffer.buffer, {0});
        commandBuffer.bindIndexBuffer(*indicesBuffer.buffer, 0, vk::IndexType::eUint32);
        
        vk::raii::DescriptorSet* lastTextureSet = nullptr;

        for(auto& drawItem : drawItems)
        {
            auto* textureSet = &buffCreator.getTextureDescriptorSets(drawItem.material->getTextureIndex());
            if(textureSet != lastTextureSet)
            {
                commandBuffer.bindDescriptorSets(
                    vk::PipelineBindPoint::eGraphics,
                    pipelineLayout, 
                    1,
                    **textureSet, 
                    {}
                );
                lastTextureSet = textureSet;
            }

            commandBuffer.bindDescriptorSets(
                vk::PipelineBindPoint::eGraphics,
                pipelineLayout, 
                0,
                *buffCreator.getUboDescriptorSets(), 
                drawItem.obj.uboOffset
            );

            commandBuffer.drawIndexed(
                drawItem.obj.indicesCount, 
                1, 
                drawItem.obj.indexOffset, 
                drawItem.obj.vertexOffset, 
                0
            );
        }
    }

private:
    VulkanDevice& vkDevice;
    BufferCreator& buffCreator;
    GpuLoader& gpuLoader;

    std::vector<DrawItem> drawItems;

    ResourceManager* resourceManager = nullptr;
};