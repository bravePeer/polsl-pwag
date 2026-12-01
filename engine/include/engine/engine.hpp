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

#include "engine/buffer_creator.hpp"
#include "engine/renderer.hpp"
#include "engine/vertex_layout.hpp"
#include "engine/gpu_allocator.hpp"
#include "engine/vulkan_device.hpp"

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
      bufferCreator(vkDevice, gpuAllocator), 
      gpuLoader(vkDevice, bufferCreator), 
      renderer(vkDevice, bufferCreator, gpuLoader), 
      gpuAllocator(vkDevice),
      immediateCommands(vkDevice)
    {
        if (!windowProvider.getFramebufferSize || !windowProvider.createSurface)
        {
            throw std::invalid_argument("WindowProvider: missing callback");
        }
        vkDevice.createInstance();
        vkDevice.createSurface();
        vkDevice.pickPhysicalDevice();
        vkDevice.createLogicalDevice();
    
        createSwapChain();
        createImageViews();
        vkDevice.createCommandPool();
        createDepthResources();

        createTextureSampler();

        createCommandBuffer();
        createSyncObjects();
    }

    ~VulkanEngine() noexcept
    {
        vkDevice.waitIdle();

        cleanupSwapChain();
    }

    void setCamera(const glm::mat4 &view, glm::mat4 proj)
    {
        bufferCreator.set(view, proj);
    }
   
    void addEntitiesToDraw(std::vector<Entity*> entitiesToRender)
    {
        renderer.addEntities(entitiesToRender);
    }

    void setResourceManager(ResourceManager* resourceManager)
    {
        renderer.setResourceManager(resourceManager);
    }

    void initBuffers(std::vector<std::unique_ptr<Entity>>& entities)
    {
        bufferCreator.addToGenerate(entities);
        bufferCreator.createBuffers();
        bufferCreator.createDescriptorSet();
        bufferCreator.bindUboOffsets();
    }

    void loadMeshes(std::vector<ResourceMesh*>& meshes)
    {
        gpuLoader.loadMeshes(meshes);
    }
    
    void loadTextures(std::vector<ResourceTexture*>& textures)
    {
        if(textures.empty())
        {
            throw std::runtime_error("Need at least one texture!");
        }
        gpuLoader.loadTextures(textures);
        bufferCreator.setTextureImage(gpuLoader.getTextureImage());
    }

    void loadMaterials(std::vector<ResourceMaterial*>& materials)
    {
        if(materials.empty())
        {
            throw std::runtime_error("Need at least one material!");
        }
        gpuLoader.loadMaterials(materials);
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
        bufferCreator.setImageSampler(&textureSampler);
    }

    void init();

    VulkanEngine(const VulkanEngine&) = delete;
    VulkanEngine& operator=(const VulkanEngine&) = delete;

    void drawFrame()
    {
        
		if (auto fenceResult = vkDevice.getDevice().waitForFences(*drawFence, vk::True, UINT64_MAX); fenceResult != vk::Result::eSuccess)
		{
			throw std::runtime_error("Failed to wait for fence! Error: " + vk::to_string(fenceResult));
		}

        auto [result, imageIndex] = swapChain.acquireNextImage(UINT64_MAX, *presentCompleteSemaphore, nullptr);

        if (result == vk::Result::eErrorOutOfDateKHR)
        {
            recreateSwapChain();
            return;
        }
        if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR)
        {
            assert(result == vk::Result::eTimeout || result == vk::Result::eNotReady);
            throw std::runtime_error("failed to acquire swap chain image!");
        }

		vkDevice.getDevice().resetFences(*drawFence);
        updateUniformBuffer(0);
        
        recordCommandBuffer(imageIndex);

        vk::PipelineStageFlags waitDestinationStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
        const vk::SubmitInfo   submitInfo{
            .waitSemaphoreCount   = 1,
            .pWaitSemaphores      = &*presentCompleteSemaphore,
            .pWaitDstStageMask    = &waitDestinationStageMask,
            .commandBufferCount   = 1,
            .pCommandBuffers      = &*commandBuffer,
            .signalSemaphoreCount = 1,
            .pSignalSemaphores    = &*renderFinishedSemaphores[imageIndex]
        };
        
        vkDevice.getQueue().submit(submitInfo, *drawFence);
             
        const vk::PresentInfoKHR presentInfoKHR{
            .waitSemaphoreCount = 1,
            .pWaitSemaphores    = &*renderFinishedSemaphores[imageIndex],
            .swapchainCount     = 1,
            .pSwapchains        = &*swapChain,
            .pImageIndices      = &imageIndex
        };
        result = vkDevice.getQueue().presentKHR(presentInfoKHR);

        if ((result == vk::Result::eSuboptimalKHR) || (result == vk::Result::eErrorOutOfDateKHR) || framebufferResized)
        {
            framebufferResized = false;
            recreateSwapChain();
            return;
        }
        else
        {
            // There are no other success codes than eSuccess; on any error code, presentKHR already threw an exception.
            assert(result == vk::Result::eSuccess);
        }
    }

    void wait()
    {
        vkDevice.waitIdle();
    }

    void setWindowResized(bool resized)
    {
        framebufferResized = resized;
    }

private:
    WindowProvider& windowProvider;
    VulkanDevice vkDevice;
    BufferCreator bufferCreator;
    GpuLoader gpuLoader;
    Renderer renderer;
    GpuAllocator gpuAllocator;
    ImmediateCommands immediateCommands;

    vk::raii::Queue graphicsQueue = nullptr;
  

    vk::raii::Semaphore presentCompleteSemaphore = nullptr;
    // vk::raii::Semaphore renderFinishedSemaphore  = nullptr;
    std::vector<vk::raii::Semaphore> renderFinishedSemaphores;
    vk::raii::Fence     drawFence                = nullptr;



    /// Chain
    vk::raii::SwapchainKHR swapChain = nullptr;
    std::vector<vk::Image> swapChainImages;
    vk::SurfaceFormatKHR   swapChainSurfaceFormat;
    vk::Extent2D           swapChainExtent;
    
    // views
    std::vector<vk::raii::ImageView> swapChainImageViews;

    vk::raii::PipelineLayout pipelineLayout = nullptr;
    vk::raii::Pipeline graphicsPipeline = nullptr;
    

    vk::raii::CommandBuffer commandBuffer = nullptr;
    vk::raii::Sampler      textureSampler     = nullptr;
    bool framebufferResized = false;

    ResourceManager* resourceManager = nullptr;

    vk::raii::ImageView textureImageView = nullptr; /// @todo Temporary here


    vk::raii::Image depthImage = nullptr;
    vk::raii::DeviceMemory  depthImageMemory = nullptr;
    vk::raii::ImageView depthImageView = nullptr;
    vk::Format depthFormat;

    vk::Format findSupportedFormat(const std::vector<vk::Format>& candidates, vk::ImageTiling tiling, vk::FormatFeatureFlags features)
    {
        for(const auto format : candidates)
        {
            vk::FormatProperties formatProperties = vkDevice.getPhysicalDevice().getFormatProperties(format);
            if(((tiling == vk::ImageTiling::eLinear) && ((formatProperties.linearTilingFeatures & features) == features))
                || ((tiling == vk::ImageTiling::eOptimal) && ((formatProperties.optimalTilingFeatures & features) == features)))
            {
                return format;
            }
        }
        throw std::runtime_error("No format supported");
    }

    vk::Format findDepthFormat()
    {
        return findSupportedFormat({vk::Format::eD32Sfloat, vk::Format::eD32SfloatS8Uint, vk::Format::eD24UnormS8Uint},
            vk::ImageTiling::eOptimal, vk::FormatFeatureFlagBits::eDepthStencilAttachment);
    }

    void createDepthResources()
    {
        depthFormat = findDepthFormat();
        std::tie(depthImage, depthImageMemory) = gpuAllocator.createImage(
            swapChainExtent.width,
            swapChainExtent.height,
            depthFormat,
            vk::ImageTiling::eOptimal,
            vk::ImageUsageFlagBits::eDepthStencilAttachment,
            vk::MemoryPropertyFlagBits::eDeviceLocal
        );

        depthImageView = immediateCommands.createImageView(depthImage, depthFormat, vk::ImageAspectFlagBits::eDepth);
    }

    void createSyncObjects()
    {
        presentCompleteSemaphore = vk::raii::Semaphore(vkDevice.getDevice(), vk::SemaphoreCreateInfo());
        drawFence                = vk::raii::Fence(vkDevice.getDevice(), {.flags = vk::FenceCreateFlagBits::eSignaled});
        for(size_t i = 0; i < swapChainImages.size(); i++)
        {
            renderFinishedSemaphores.emplace_back(vkDevice.getDevice(), vk::SemaphoreCreateInfo());
        }
    }

    void recreateFinishedSemaphores()
    {
        for(size_t i = 0; i < swapChainImages.size(); i++)
        {
            renderFinishedSemaphores.emplace_back(vkDevice.getDevice(), vk::SemaphoreCreateInfo());
        }
    }

    void recreateSwapChain()
    {
        auto [width, height] = windowProvider.getFramebufferSize();
        if(width == 0 || height == 0)
        {
            return;
        }

        vkDevice.waitIdle();
        cleanupSwapChain();
        createSwapChain();
        recreateFinishedSemaphores();
        createImageViews();
        createDepthResources();
    }

    void cleanupSwapChain()
    {
        swapChainImageViews.clear();
        swapChain = nullptr;
        renderFinishedSemaphores.clear();
    }
    
    vk::SurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& availableFormats) {
        const auto formatIt = std::ranges::find_if(
            availableFormats,
            [](const auto &format) { 
                return (format.format == vk::Format::eB8G8R8A8Srgb 
                    && format.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear); 
            }
        );
        return formatIt != availableFormats.end() ? *formatIt : availableFormats[0];
    }

    vk::Extent2D chooseSwapExtent(vk::SurfaceCapabilitiesKHR const &capabilities)
    {
        // currentExtent is only set to the special "undefined" value described above
        // when the window manager lets us choose the extent ourselves; any other value
        // means the vkDevice.getSurface() already dictates a fixed extent that we must use as-is.
        if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max())
        {
            return capabilities.currentExtent;
        }

        auto [framebufferWidth, framebufferHeight] = windowProvider.getFramebufferSize();

        return {
            std::clamp<uint32_t>(framebufferWidth, capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
            std::clamp<uint32_t>(framebufferHeight, capabilities.minImageExtent.height, capabilities.maxImageExtent.height)
        };
    }

    uint32_t chooseSwapMinImageCount(vk::SurfaceCapabilitiesKHR const &surfaceCapabilities)
    {
        auto minImageCount = std::max(3u, surfaceCapabilities.minImageCount);
        if ((0 < surfaceCapabilities.maxImageCount) && (surfaceCapabilities.maxImageCount < minImageCount))
        {
            minImageCount = surfaceCapabilities.maxImageCount;
        }
        return minImageCount;
    }

    void createSwapChain()
    {
        vk::SurfaceCapabilitiesKHR surfaceCapabilities = vkDevice.getPhysicalDevice().getSurfaceCapabilitiesKHR(*vkDevice.getSurface());
        swapChainExtent = chooseSwapExtent(surfaceCapabilities);
        uint32_t minImageCount = chooseSwapMinImageCount(surfaceCapabilities);

        std::vector<vk::SurfaceFormatKHR> availableFormats = vkDevice.getPhysicalDevice().getSurfaceFormatsKHR(*vkDevice.getSurface());
        swapChainSurfaceFormat = chooseSwapSurfaceFormat(availableFormats);

        vk::SwapchainCreateInfoKHR info{
            .surface          = *vkDevice.getSurface(),
            .minImageCount    = minImageCount,
            .imageFormat      = swapChainSurfaceFormat.format,
            .imageColorSpace  = swapChainSurfaceFormat.colorSpace,
            .imageExtent      = swapChainExtent,
            .imageArrayLayers = 1,
            .imageUsage       = vk::ImageUsageFlagBits::eColorAttachment,
            .imageSharingMode = vk::SharingMode::eExclusive,
            .preTransform     = surfaceCapabilities.currentTransform,
            .compositeAlpha   = vk::CompositeAlphaFlagBitsKHR::eOpaque,
            .presentMode      = vk::PresentModeKHR::eFifo,
            .clipped          = true
        };
        swapChain = vk::raii::SwapchainKHR(vkDevice.getDevice(), info);
        swapChainImages = swapChain.getImages();
    }

    void createImageViews()
    {
        assert(swapChainImageViews.empty());

        vk::ImageViewCreateInfo imageViewCreateInfo{ 
            .viewType         = vk::ImageViewType::e2D,
            .format           = swapChainSurfaceFormat.format,
            .subresourceRange = { vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1 }
        };

        for (const auto& image : swapChainImages)
        {
            imageViewCreateInfo.image = image;
            swapChainImageViews.emplace_back(vkDevice.getDevice(), imageViewCreateInfo);
        }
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

        const auto& setLayouts = bufferCreator.getDescriptorSetLayouts();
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
                .pColorAttachmentFormats = &swapChainSurfaceFormat.format,
                .depthAttachmentFormat = depthFormat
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
        bufferCreator.updateUbo(currentImage);
    }

    void recordCommandBuffer(uint32_t imageIndex)
    {
        commandBuffer.begin({});

        // Transition the image layout for rendering
        immediateCommands.transitionImageLayout(
            commandBuffer,
            swapChainImages[imageIndex],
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
            *depthImage,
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
            .imageView   = swapChainImageViews[imageIndex],
            .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
            .loadOp      = vk::AttachmentLoadOp::eClear,
            .storeOp     = vk::AttachmentStoreOp::eStore,
            .clearValue  = clearColor
        };
        
        vk::ClearValue clearDepth = vk::ClearDepthStencilValue(1.0f, 0);
        vk::RenderingAttachmentInfo depthAttachmentInfo = {
            .imageView = depthImageView,
            .imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
            .loadOp = vk::AttachmentLoadOp::eClear,
            .storeOp = vk::AttachmentStoreOp::eDontCare,
            .clearValue = clearDepth
        };

        // Set up the rendering info
        vk::RenderingInfo renderingInfo = {
            .renderArea           = {.offset = {0, 0}, .extent = swapChainExtent},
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
            swapChainImages[imageIndex],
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