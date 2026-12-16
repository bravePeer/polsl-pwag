#pragma once
#include <vector>
#include "component/entity.hpp"
#include "component/component_mesh_renderer.hpp"
#include <vulkan/vulkan_raii.hpp>
#include "resource/resource_manager.hpp"
#include "engine/gpu_resource_manager.hpp"
#include <algorithm>
#include "resource/resource_material.hpp"
#include "engine/vulkan_device.hpp"
#include "engine/descriptor_manager.hpp"
#include "component/component_transform.hpp"
#include "component/component_camera.hpp"
#include "engine/gpu_storage.hpp"
#include "engine/graphics_pipeline.hpp"
#include "engine/vertex_layout.hpp"
#include <optional>
#include <array>
#include "component/component_light.hpp"

struct PushConstant
{
    uint32_t flags;
    uint32_t materialIndex;
};

class SceneRenderer
{
public:
    SceneRenderer(VulkanDevice& vkDevice, GpuAllocator& gpuAllocator, GpuResourceManager& gpuResourceManager)
    : vkDevice(vkDevice), 
      gpuResourceManager(gpuResourceManager), 
      descriptorManger(vkDevice), 
      uboStorageFrame(vkDevice, gpuAllocator),
      uboStorageLight(vkDevice, gpuAllocator),
      uboStorageModel(vkDevice, gpuAllocator)
    { }

    // Most expensive, rare change
    // 1. pipeline / shader
    // 2. material / texture
    // 3. mesh
    // 4. object
    struct DrawItem
    {
        struct Object
        {
            uint32_t indicesCount;
            uint32_t indexOffset;
            int32_t vertexOffset;
        };

        const ResourceMaterial* material = nullptr;
        const ResourceMesh* mesh = nullptr;
        ComponentTransform* transform = nullptr;
        Object obj;
        uint32_t textureSlot;
        uint32_t objectIndex;
    };

    void init(uint32_t maxObjects, const std::vector<GpuImage>& images, vk::raii::Sampler& sampler, vk::Format colorFormat, vk::Format depthFormat)
    {
        uboStorageFrame.create(1);
        uboStorageLight.create(kMaxLights);
        uboStorageModel.create(maxObjects);
        descriptorManger.createDescriptorSet(
            uboStorageFrame.getBuffer(), 
            uboStorageLight.getBuffer(), 
            gpuResourceManager.getMaterialBuffer(), 
            uboStorageModel.getBuffer(), 
            images, 
            sampler
        );
        pipeline.emplace(vkDevice, createPipelineConfig(colorFormat, depthFormat));
    }

    void updateCamera(Entity* entityCamera)
    {
        auto* camera = entityCamera->getComponent<ComponentCamera>();
        auto* cameraPos = entityCamera->getComponent<ComponentTransform>();
        uboFrame.view = camera->getViewMatrix();
        uboFrame.proj = camera->getProjectionMatrix();
        uboFrame.cameraPos = cameraPos->getWorldPosition(); 
    }

    void updateSun(glm::vec3 position, glm::vec3 color, glm::vec3 direction, float intensity, float ambientStrngth)
    {
        uboFrame.sunPosition = position;
        uboFrame.sunIntensity = intensity;
        uboFrame.sunColor = color;
        uboFrame.ambientStrength = ambientStrngth;
        uboFrame.sunDirection = direction;
    }

    void addLightEntities(const std::span<Entity*> entitiesWithLight)
    {
        lights.clear();
        for(uint32_t i = 0; i < entitiesWithLight.size(); i++)
        {
            if(lights.size() == kMaxLights)
            {
                break;
            }
            const auto& entity = entitiesWithLight[i];
            const auto& light = entity->getComponent<ComponentLight>();
            const auto& transform = entity->getComponent<ComponentTransform>();

            lights.push_back(UboLight{
                .position = transform->getWorldPosition(),
                .type = static_cast<UboLightType>(light->getLightType()),
                .color = light->getColor(),
                .intensity = light->getIntensity(),
                .direction = transform->getWorldRotation() * light->getDirection(),
                .range = light->getRange()
            });
        }
        uboFrame.lightCount = static_cast<uint32_t>(lights.size());
    }

    void addEntities(const std::vector<Entity*>& entitiesToRender)
    {
        drawItems.clear();
        for(uint32_t i = 0; i < entitiesToRender.size(); i++)
        {
            const auto& entity = entitiesToRender[i];
            const auto& meshRender = entity->getComponent<ComponentMeshRenderer>();
            const auto& transform = entity->getComponent<ComponentTransform>();
            const auto& mesh = meshRender->getMesh();
            const auto& meshLocation = mesh->getMeshLocation();

            for(const auto& subMesh : mesh->getMeshData()->subMeshes)
            {
                drawItems.push_back({
                    .material = meshRender->getMaterial(subMesh.materialSlot),
                    .mesh = mesh,
                    .transform = transform,
                    .obj = {
                        .indicesCount = subMesh.indicesCount,
                        .indexOffset = static_cast<uint32_t>(meshLocation.indexOffset + subMesh.indexOffset),
                        .vertexOffset = static_cast<int32_t>(meshLocation.vertexOffset),
                    },
                    .textureSlot = meshRender->getTextureIndex(subMesh.materialSlot),
                    .objectIndex = i
                });
            }
        }

        std::ranges::sort(drawItems, {}, [](const DrawItem& d) {
            return std::pair(d.material->getIndex(), d.obj.indexOffset);
        });
    }

    void updateUboFrame(uint32_t frame)
    {
        uboStorageFrame.write(frame, 0, uboFrame);
    }

    void updateUboLights(uint32_t frame)
    {
        uboStorageLight.write(frame, 0, lights);
    }

    void updateUboModel(uint32_t frame)
    {
        for(uint32_t i = 0; i < drawItems.size(); i++)
        {
            UboModel ubo = {
                .model = drawItems[i].transform->getWorldTransform(),
                .normalMatrix = drawItems[i].transform->getNormalMatrix()
            };
            uboStorageModel.write(frame, drawItems[i].objectIndex, ubo);
        }
    }

    void render(vk::raii::CommandBuffer& commandBuffer, uint32_t frame)
    {
        assert(pipeline);
        
        // Rendering commands will go here
        commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *pipeline->getPipeline());
        
        renderMeshes(commandBuffer, frame);
    }

    void renderMeshes(vk::raii::CommandBuffer& commandBuffer, uint32_t frame)
    {   
        auto& veticesBuffer = gpuResourceManager.getVertexBuffer();
        auto& indicesBuffer = gpuResourceManager.getIndexBuffer();
        
        /// Load all verticies and indicies
        commandBuffer.bindVertexBuffers(0, *veticesBuffer.buffer, {0});
        commandBuffer.bindIndexBuffer(*indicesBuffer.buffer, 0, vk::IndexType::eUint32);

        std::array<uint32_t, 2> offsets{
            uboStorageFrame.offset(frame, 0),
            uboStorageLight.offset(frame, 0),
        };

        commandBuffer.bindDescriptorSets(
            vk::PipelineBindPoint::eGraphics,
            pipeline->getPipelineLayout(), 
            0,
            *descriptorManger.getUboFrameDescriptorSet(), 
            offsets
        );

        vk::raii::DescriptorSet* lastTextureSet = nullptr;

        for(uint32_t i = 0; i < drawItems.size(); i++)
        {
            auto& drawItem = drawItems[i];

            auto* textureSet = &descriptorManger.getTextureDescriptorSets(drawItem.textureSlot);
            if(textureSet != lastTextureSet)
            {
                commandBuffer.bindDescriptorSets(
                    vk::PipelineBindPoint::eGraphics,
                    pipeline->getPipelineLayout(), 
                    1,
                    **textureSet,
                    {}
                );
                lastTextureSet = textureSet;
            }

            PushConstant pc{
                .flags = 1,
                .materialIndex = drawItem.material->getIndex()
            };
            
            commandBuffer.pushConstants<PushConstant>(
                pipeline->getPipelineLayout(), 
                vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment, 
                0, 
                pc
            );

            commandBuffer.bindDescriptorSets(
                vk::PipelineBindPoint::eGraphics,
                pipeline->getPipelineLayout(), 
                2,
                *descriptorManger.getUboModelDescriptorSet(), 
                uboStorageModel.offset(frame, drawItems[i].objectIndex)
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

    const std::array<vk::DescriptorSetLayout, 3>& getDescriptorSetLayouts()
    {
        return descriptorManger.getDescriptorSetLayouts();
    }

private:
    VulkanDevice& vkDevice;
    GpuResourceManager& gpuResourceManager;
    DescriptorManager descriptorManger;
    std::optional<GraphicsPipeline> pipeline;
    
    GpuUniformStorage<UboFrame> uboStorageFrame;
    GpuShaderStorage<UboLight> uboStorageLight;
    GpuUniformStorage<UboModel> uboStorageModel;
    
    UboFrame uboFrame;
    std::vector<DrawItem> drawItems;
    std::vector<UboLight> lights;

    GraphicsPipelineConfig createPipelineConfig(vk::Format colorFormat, vk::Format depthFormat)
    {
        static const std::array<vk::PushConstantRange, 1> pushConstants = {{
            {
                .stageFlags = vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
                .offset = 0,
                .size = sizeof(PushConstant)
            }
        }};

        GraphicsPipelineConfig config{
            .shaderPath = "shaders/slang.spv",
            .colorFormat = colorFormat,
            .depthFormat = depthFormat,
            .setLayouts = getDescriptorSetLayouts(),
            .pushConstants = pushConstants,
            .vertexBindings = getBindingDescriptions(),
            .vertexAttributes = getAttributeDescriptions(),
            .depthTest = true,
            .blending = true,
            .depthWrite = true
        };
        return config;
    }
};