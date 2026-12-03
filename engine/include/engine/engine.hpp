#pragma once
#include <vulkan/vulkan_raii.hpp>
#include <iostream>
#include <stdexcept>
#include <cstdlib>
#include <map>
#include <fstream>
#include <chrono>
#include <functional>
#include <optional>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "engine/config.hpp"
#include "engine/shader_loader.hpp"

#include "engine/culling.hpp"
#include "resource/resource_manager.hpp"

#include "engine/vulkan_device.hpp"
#include "engine/swapchain.hpp"
#include "engine/scene_renderer.hpp"
#include "engine/vertex_layout.hpp"
#include "engine/gpu_allocator.hpp"
#include "engine/depth_target.hpp"

struct PushConstant
{
    uint32_t flags;
};

/// @todo Add setupDebugMessenger();
class VulkanEngine
{
public:
    explicit VulkanEngine(WindowProvider& windowProvider)
    : windowProvider(windowProvider),
      vkDevice(windowProvider),
      gpuAllocator(vkDevice),
      immediateCommands(vkDevice),
      gpuResourceManager(vkDevice, gpuAllocator, immediateCommands), 
      renderer(vkDevice, gpuAllocator, gpuResourceManager),
      swapchain(windowProvider, vkDevice),
      depthTarget(gpuAllocator, immediateCommands)
    {
        depthTarget.create(swapchain.getExtent());

        createTextureSampler();

        createCommandBuffer();
        createSyncObjects();
    }

    ~VulkanEngine() noexcept
    {
        vkDevice.waitIdle();
    }

    void updateCamera(Entity* entity)
    {
        renderer.updateCamera(entity);
    }
   
    void addEntitiesToDraw(std::vector<Entity*> entitiesToRender)
    {
        renderer.addEntities(entitiesToRender);
    }

    void initBuffers(std::vector<std::unique_ptr<Entity>>& entities)
    {
        renderer.init(entities.size(), gpuResourceManager.getTextureImage(), textureSampler);
    }

    void loadMeshes(std::vector<ResourceMesh*>& meshes)
    {
        gpuResourceManager.loadMeshes(meshes);
    }
    
    void loadTextures(std::vector<ResourceTexture*>& textures)
    {
        if(textures.empty())
        {
            throw std::runtime_error("Need at least one texture!");
        }
        gpuResourceManager.loadTextures(textures);
    }

    void loadMaterials(std::vector<ResourceMaterial*>& materials)
    {
        if(materials.empty())
        {
            throw std::runtime_error("Need at least one material!");
        }
        gpuResourceManager.loadMaterials(materials);
    }
    
    void notifyWindowResized()
    {
        framebufferResized = true;
    }

    void createTextureSampler()
    {
        vk::PhysicalDeviceProperties properties = vkDevice.getPhysicalDevice().getProperties();
        vk::SamplerCreateInfo samplerInfo = {
            .magFilter        = vk::Filter::eLinear,
            .minFilter        = vk::Filter::eLinear,
            .mipmapMode       = vk::SamplerMipmapMode::eLinear,
            .addressModeU     = vk::SamplerAddressMode::eRepeat,
            .addressModeV     = vk::SamplerAddressMode::eRepeat,
            .addressModeW     = vk::SamplerAddressMode::eRepeat,
            .anisotropyEnable = vk::True,
            .maxAnisotropy    = properties.limits.maxSamplerAnisotropy,
            .compareEnable    = vk::False,
            .compareOp        = vk::CompareOp::eAlways
        };

        textureSampler = vk::raii::Sampler(vkDevice.getDevice(), samplerInfo);
    }

    void init();

    VulkanEngine(const VulkanEngine&) = delete;
    VulkanEngine& operator=(const VulkanEngine&) = delete;

    void recreate()
    {
        if(swapchain.recreate())
        {
            depthTarget.recreate(swapchain.getExtent());
        }
    }

    void drawFrame()
    {
        
		if (auto fenceResult = vkDevice.getDevice().waitForFences(*drawFence, vk::True, UINT64_MAX); fenceResult != vk::Result::eSuccess)
		{
			throw std::runtime_error("Failed to wait for fence! Error: " + vk::to_string(fenceResult));
		}

        auto imageIndex = swapchain.acquire(presentCompleteSemaphore);
        if(!imageIndex.has_value())
        {
            recreate();
            return;
        }

		vkDevice.getDevice().resetFences(*drawFence);
        updateUniformBuffer(0);
        
        recordCommandBuffer(*imageIndex);

        vk::PipelineStageFlags waitDestinationStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
        const vk::SubmitInfo   submitInfo{
            .waitSemaphoreCount   = 1,
            .pWaitSemaphores      = &*presentCompleteSemaphore,
            .pWaitDstStageMask    = &waitDestinationStageMask,
            .commandBufferCount   = 1,
            .pCommandBuffers      = &*commandBuffer,
            .signalSemaphoreCount = 1,
            .pSignalSemaphores    = &*swapchain.getRenderFinished(*imageIndex)
        };

        vkDevice.getQueue().submit(submitInfo, *drawFence);
             
        if(!swapchain.present(*imageIndex) || framebufferResized)
        {
            framebufferResized = false;
            recreate();
        }
    }

    void wait()
    {
        vkDevice.waitIdle();
    }

private:
    WindowProvider& windowProvider;
    VulkanDevice vkDevice;
    GpuAllocator gpuAllocator;
    ImmediateCommands immediateCommands;
    GpuResourceManager gpuResourceManager;
    SceneRenderer renderer;

    /// @brief In FrameSync
    vk::raii::Fence     drawFence                = nullptr;
    vk::raii::Semaphore presentCompleteSemaphore = nullptr;

    vk::raii::PipelineLayout pipelineLayout = nullptr;
    vk::raii::Pipeline graphicsPipeline = nullptr;

    vk::raii::CommandBuffer commandBuffer = nullptr;
    vk::raii::Sampler      textureSampler     = nullptr;
    bool framebufferResized = false;

    Swapchain swapchain;
    DepthTarget depthTarget;

    void createSyncObjects()
    {
        presentCompleteSemaphore = vk::raii::Semaphore(vkDevice.getDevice(), vk::SemaphoreCreateInfo());
        drawFence                = vk::raii::Fence(vkDevice.getDevice(), {.flags = vk::FenceCreateFlagBits::eSignaled});
    }

    void createGraphicsPipeline()
    {
        ShaderLoader shaders(vkDevice.getDevice(), "shaders/slang.spv");
        
        std::vector<vk::DynamicState> dynamicStates = {vk::DynamicState::eViewport, vk::DynamicState::eScissor};

        auto bindingDescription = getBindingDescription();
        auto attributeDescriptions = getAttributeDescriptions();
        vk::PipelineVertexInputStateCreateInfo vertexInputInfo = {
            .vertexBindingDescriptionCount = 1,
            .pVertexBindingDescriptions = &bindingDescription,
            .vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size()),
            .pVertexAttributeDescriptions = attributeDescriptions.data()
        };

        vk::Extent2D swapChainExtent = swapchain.getExtent();
        vk::PipelineInputAssemblyStateCreateInfo inputAssembly{
            .topology = vk::PrimitiveTopology::eTriangleList
        };
        vk::Viewport viewport{
            0.0f, 0.0f, 
            static_cast<float>(swapChainExtent.width), 
            static_cast<float>(swapChainExtent.height), 
            0.0f, 1.0f
        };

        vk::Rect2D scissor{vk::Offset2D{ 0, 0 }, swapChainExtent};

        vk::PipelineDynamicStateCreateInfo dynamicState{
            .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
            .pDynamicStates = dynamicStates.data()
        };
        vk::PipelineViewportStateCreateInfo viewportState{
            .viewportCount = 1, 
            .pViewports = &viewport, 
            .scissorCount = 1, 
            .pScissors = &scissor
        };


        vk::PipelineRasterizationStateCreateInfo rasterizer{
            .depthClampEnable        = vk::False,
            .rasterizerDiscardEnable = vk::False,
            .polygonMode             = vk::PolygonMode::eFill,
            .cullMode                = vk::CullModeFlagBits::eBack,
            .frontFace               = vk::FrontFace::eCounterClockwise,
            .depthBiasEnable         = vk::False,
            .lineWidth               = 1.0f
        };

        vk::PipelineMultisampleStateCreateInfo multisampling{
            .rasterizationSamples = vk::SampleCountFlagBits::e1, 
            .sampleShadingEnable = vk::False
        };

        vk::PipelineColorBlendAttachmentState colorBlendAttachment{
            .blendEnable         = vk::True,
            .srcColorBlendFactor = vk::BlendFactor::eSrcAlpha,
            .dstColorBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
            .colorBlendOp        = vk::BlendOp::eAdd,
            .srcAlphaBlendFactor = vk::BlendFactor::eOne,
            .dstAlphaBlendFactor = vk::BlendFactor::eZero,
            .alphaBlendOp        = vk::BlendOp::eAdd,
            .colorWriteMask      = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
        };

        vk::PipelineColorBlendStateCreateInfo colorBlending{
            .logicOpEnable = vk::False,
            .logicOp = vk::LogicOp::eCopy, 
            .attachmentCount = 1, 
            .pAttachments = &colorBlendAttachment
        };
        
        vk::PushConstantRange pushRange = {
            .stageFlags = vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
            .offset = 0,
            .size = sizeof(PushConstant)
        };

        const auto& setLayouts = renderer.getDescriptorSetLayouts();
        vk::PipelineLayoutCreateInfo pipelineLayoutInfo{ 
            .setLayoutCount = setLayouts.size(),
            .pSetLayouts = setLayouts.data(),
            .pushConstantRangeCount = 1,
            .pPushConstantRanges = &pushRange
        };
        
        vk::PipelineDepthStencilStateCreateInfo depthStencil = {
            .depthTestEnable = vk::True,
            .depthWriteEnable = vk::True,
            .depthCompareOp = vk::CompareOp::eLess,
            .depthBoundsTestEnable = vk::False,
            .stencilTestEnable = vk::False
        };

        pipelineLayout = vk::raii::PipelineLayout(vkDevice.getDevice(), pipelineLayoutInfo);

        vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> pipelineCreateInfoChain = {
            {
                .stageCount          = 2,
                .pStages             = shaders.getShaderStages(),
                .pVertexInputState   = &vertexInputInfo,
                .pInputAssemblyState = &inputAssembly,
                .pViewportState      = &viewportState,
                .pRasterizationState = &rasterizer,
                .pMultisampleState   = &multisampling,
                .pDepthStencilState  = &depthStencil,
                .pColorBlendState    = &colorBlending,
                .pDynamicState       = &dynamicState,
                .layout              = pipelineLayout,
                .renderPass          = nullptr
            },
            {
                .colorAttachmentCount = 1, 
                .pColorAttachmentFormats = &swapchain.getFormat(),
                .depthAttachmentFormat = depthTarget.getFormat()
            }
        };

        graphicsPipeline = vk::raii::Pipeline(vkDevice.getDevice(), nullptr, 
            pipelineCreateInfoChain.get<vk::GraphicsPipelineCreateInfo>()
        );
    }

    const uint32_t frameIndex = 0;
    
    void createCommandBuffer()
    {
        vk::CommandBufferAllocateInfo allocInfo{ 
            .commandPool = vkDevice.getCommandPool(), 
            .level = vk::CommandBufferLevel::ePrimary, .commandBufferCount = 1 
        };
        commandBuffer = std::move(vk::raii::CommandBuffers(vkDevice.getDevice(), allocInfo).front());
    }

    void updateUniformBuffer(uint32_t currentImage)
    {
        renderer.updateUniformBuffers();
    }

    void recordCommandBuffer(uint32_t imageIndex)
    {
        vk::Extent2D swapChainExtent = swapchain.getExtent();
        commandBuffer.begin({});

        // Transition the image layout for rendering
        immediateCommands.transitionImageLayout(
            commandBuffer,
            swapchain.getImage(imageIndex),
            vk::ImageLayout::eUndefined,
            vk::ImageLayout::eColorAttachmentOptimal,
            {},
            vk::AccessFlagBits2::eColorAttachmentWrite,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            vk::ImageAspectFlagBits::eColor
        );

        immediateCommands.transitionImageLayout(
            commandBuffer,
            depthTarget.getImage(),
            vk::ImageLayout::eUndefined,
            vk::ImageLayout::eDepthAttachmentOptimal,
            vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
            vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
            vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
            vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
            vk::ImageAspectFlagBits::eDepth
        );

        // Set up the color attachment
        vk::ClearValue clearColor = vk::ClearColorValue(0.0f, 0.0f, 0.0f, 1.0f);
        vk::RenderingAttachmentInfo attachmentInfo = {
            .imageView   = swapchain.getImageView(imageIndex),
            .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
            .loadOp      = vk::AttachmentLoadOp::eClear,
            .storeOp     = vk::AttachmentStoreOp::eStore,
            .clearValue  = clearColor
        };
        
        vk::ClearValue clearDepth = vk::ClearDepthStencilValue(1.0f, 0);
        vk::RenderingAttachmentInfo depthAttachmentInfo = {
            .imageView = depthTarget.getImageView(),
            .imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
            .loadOp = vk::AttachmentLoadOp::eClear,
            .storeOp = vk::AttachmentStoreOp::eDontCare,
            .clearValue = clearDepth
        };

        // Set up the rendering info
        vk::RenderingInfo renderingInfo = {
            .renderArea           = {
                .offset = {0, 0}, 
                .extent = swapChainExtent
            },
            .layerCount           = 1,
            .colorAttachmentCount = 1,
            .pColorAttachments    = &attachmentInfo,
            .pDepthAttachment = &depthAttachmentInfo
        };

        // Begin rendering
        commandBuffer.beginRendering(renderingInfo);

        // Rendering commands will go here
        commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *graphicsPipeline);
        commandBuffer.setViewport(0, 
            vk::Viewport{
                0.0f, 
                static_cast<float>(swapChainExtent.height), 
                static_cast<float>(swapChainExtent.width), 
                -static_cast<float>(swapChainExtent.height), 
                0.0f,
                1.0f
            }
        );
        commandBuffer.setScissor(0, vk::Rect2D{{0, 0}, swapChainExtent});
        
        PushConstant pc{
            .flags = 4
        };
        
        commandBuffer.pushConstants<PushConstant>(
            *pipelineLayout, 
            vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment, 
            0, 
            pc
        );

        renderer.renderMeshes(commandBuffer, pipelineLayout);

        // End rendering
        commandBuffer.endRendering();

        // Transition the image layout for presentation
        immediateCommands.transitionImageLayout(
            commandBuffer,
            swapchain.getImage(imageIndex),
            vk::ImageLayout::eColorAttachmentOptimal,
            vk::ImageLayout::ePresentSrcKHR,
            vk::AccessFlagBits2::eColorAttachmentWrite,
            {},
            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            vk::PipelineStageFlagBits2::eBottomOfPipe,
            vk::ImageAspectFlagBits::eColor
        );

        commandBuffer.end();
    }
};