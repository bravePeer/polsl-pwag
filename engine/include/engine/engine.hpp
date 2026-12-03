#pragma once
#include <vulkan/vulkan_raii.hpp>
#include <optional>
#include "engine/vulkan_device.hpp"
#include "engine/swapchain.hpp"
#include "engine/scene_renderer.hpp"
#include "engine/gpu_allocator.hpp"
#include "engine/depth_target.hpp"

/// @todo Add setupDebugMessenger();
class VulkanEngine
{
public:
    explicit VulkanEngine(WindowProvider& windowProvider)
    : vkDevice(windowProvider),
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
        renderer.init(entities.size(), gpuResourceManager.getTextureImage(), textureSampler, swapchain.getFormat(), depthTarget.getFormat());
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
        updateUniformBuffer();
        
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
    VulkanDevice vkDevice;
    GpuAllocator gpuAllocator;
    ImmediateCommands immediateCommands;
    GpuResourceManager gpuResourceManager;
    SceneRenderer renderer;

    /// @brief In FrameSync
    vk::raii::Fence     drawFence                = nullptr;
    vk::raii::Semaphore presentCompleteSemaphore = nullptr;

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

    void createCommandBuffer()
    {
        vk::CommandBufferAllocateInfo allocInfo{ 
            .commandPool = vkDevice.getCommandPool(), 
            .level = vk::CommandBufferLevel::ePrimary, .commandBufferCount = 1 
        };
        commandBuffer = std::move(vk::raii::CommandBuffers(vkDevice.getDevice(), allocInfo).front());
    }

    void updateUniformBuffer()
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

        renderer.render(commandBuffer);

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