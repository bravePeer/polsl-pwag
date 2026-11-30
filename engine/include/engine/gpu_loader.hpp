#pragma once
#include <vulkan/vulkan_raii.hpp>
#include <cstdint>
#include <functional>
#include "resource/resource_mesh.hpp"
#include "resource/resource_texture.hpp"
#include <vector>
#include "engine/context.hpp"
#include "engine/gpu_buffer.hpp"

/// @brief Loads resources to GPU memory
class GpuLoader
{
public:
    explicit GpuLoader(VulkanContext vkContext)
    : vkContext(vkContext)
    { }

    const GpuBuffer& getVertexBuffer() const
    {
        return vertexBuffer;
    }

    const GpuBuffer& getIndexBuffer() const
    {
        return indexBuffer;
    }

    void loadMeshes(std::vector<ResourceMesh*>& meshes)
    {
        if(meshes.empty())
        {
            /// @todo Add log "Nothing laoded"
            return;
        }
        auto [verticiesSize, indiciesSize] = getSizes(meshes);

        createVertexBuffer(meshes, verticiesSize);
        createIndexBuffer(meshes, indiciesSize);
    }

    void loadTextures(std::vector<ResourceTexture*>& textures)
    {
        if(textures.empty())
        {
            /// @todo Add log "Nothing laoded"
            return;
        }

        vk::DeviceSize bufferSize = 0;
        for(auto& t : textures)
        {
            vk::DeviceSize textureSize = t->getSize();
            bufferSize = textureSize > bufferSize ? textureSize : bufferSize;
        }
        
        if(bufferSize == 0)
        {
            /// @todo Something went wrong why is 0?
            return;
        }

        auto stagingBuffer = createBuffer(
            bufferSize,
            vk::BufferUsageFlagBits::eTransferSrc,
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        );
        auto stagingData = static_cast<uint8_t*>(stagingBuffer.bufferMemory.mapMemory(0, bufferSize));
        
        for(auto& texture : textures)
        {
            texture->setIndex(static_cast<uint32_t>(gpuImages.size()));
            gpuImages.push_back({});
            auto& gpuImage = gpuImages.back();

            memcpy(stagingData, &texture->getData()[0], texture->getSize());
            
            std::tie(gpuImage.image, gpuImage.imageMemory) = createImage(texture->getWidth(),
                texture->getHeight(),
                vk::Format::eR8G8B8A8Srgb,
                vk::ImageTiling::eOptimal,
                vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled,
                vk::MemoryPropertyFlagBits::eDeviceLocal
            );
        
            vk::raii::CommandBuffer commandBuffer = beginSingleTimeCommands();
            transitionImageLayout(commandBuffer, gpuImage.image, vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal);
            copyBufferToImage(commandBuffer, stagingBuffer.buffer, gpuImage.image, 
            static_cast<uint32_t>(texture->getWidth()), static_cast<uint32_t>(texture->getHeight()));
            
            transitionImageLayout(commandBuffer, gpuImage.image, vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eShaderReadOnlyOptimal);
            endSingleTimeCommands(std::move(commandBuffer));
            
            gpuImage.imageView = createImageView(*gpuImage.image, vk::Format::eR8G8B8A8Srgb);
        }
        stagingBuffer.bufferMemory.unmapMemory();
    }

    const std::vector<GpuImage>& getTextureImage() const
    {
        return gpuImages;
    }

        std::pair<vk::raii::Image, vk::raii::DeviceMemory> createImage(uint32_t width, uint32_t height, vk::Format format, vk::ImageTiling tiling, vk::ImageUsageFlags usage, vk::MemoryPropertyFlags properties)
    {
        const auto& device = vkContext.device;
        vk::ImageCreateInfo imageInfo = {
            .imageType = vk::ImageType::e2D,
            .format = format,
            .extent = {
                .width = width, 
                .height = height, 
                .depth = 1
            },
            .mipLevels = 1,
            .arrayLayers = 1,
            .samples = vk::SampleCountFlagBits::e1,
            .tiling = tiling,
            .usage = usage,
            .sharingMode = vk::SharingMode::eExclusive
        };

        vk::raii::Image image = vk::raii::Image(device, imageInfo);

        vk::MemoryRequirements memRequirements = image.getMemoryRequirements();
        vk::MemoryAllocateInfo allocInfo = {
            .allocationSize  = memRequirements.size,
            .memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties)
        };
        vk::raii::DeviceMemory imageMemory = vk::raii::DeviceMemory(device, allocInfo);
        image.bindMemory(imageMemory, 0);

        return {std::move(image), std::move(imageMemory)};
    }

private:
    VulkanContext vkContext;

    /// Resource GPU storage
    GpuBuffer vertexBuffer;
    GpuBuffer indexBuffer;
    // GpuImage gpuImage;
    std::vector<GpuImage> gpuImages;

    void transitionImageLayout(vk::raii::CommandBuffer &commandBuffer, const vk::raii::Image &image, vk::ImageLayout oldLayout, vk::ImageLayout newLayout)
    {
        vk::ImageMemoryBarrier barrier = {
            .oldLayout = oldLayout,
            .newLayout           = newLayout,
            .srcQueueFamilyIndex = vk::QueueFamilyIgnored,
            .dstQueueFamilyIndex = vk::QueueFamilyIgnored,
            .image               = image,
            .subresourceRange    = {
                .aspectMask = vk::ImageAspectFlagBits::eColor, 
                .levelCount = 1, 
                .layerCount = 1
            }
        };

        
        vk::PipelineStageFlags sourceStage;
        vk::PipelineStageFlags destinationStage;

        if (oldLayout == vk::ImageLayout::eUndefined && newLayout == vk::ImageLayout::eTransferDstOptimal)
        {
            barrier.srcAccessMask = {};
            barrier.dstAccessMask = vk::AccessFlagBits::eTransferWrite;

            sourceStage      = vk::PipelineStageFlagBits::eTopOfPipe;
            destinationStage = vk::PipelineStageFlagBits::eTransfer;
        }
        else if (oldLayout == vk::ImageLayout::eTransferDstOptimal && newLayout == vk::ImageLayout::eShaderReadOnlyOptimal)
        {
            barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
            barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;

            sourceStage      = vk::PipelineStageFlagBits::eTransfer;
            destinationStage = vk::PipelineStageFlagBits::eFragmentShader;
        }
        else
        {
            throw std::invalid_argument("unsupported layout transition!");
        }

        commandBuffer.pipelineBarrier(sourceStage, destinationStage, {}, {}, {}, barrier);
    }

    vk::raii::ImageView createImageView(const vk::Image& image, vk::Format format)
    {
        vk::ImageViewCreateInfo viewInfo = {
            .image = image,
            .viewType = vk::ImageViewType::e2D,
            .format = format,
            .subresourceRange = {
                .aspectMask = vk::ImageAspectFlagBits::eColor,
                .baseMipLevel = 0,
                .levelCount = 1,
                .baseArrayLayer  = 0,
                .layerCount = 1
            },
        };
        return vk::raii::ImageView(vkContext.device, viewInfo);
    }

    void createTextureImageView()
    {
        // vkContext.textureImageView = createImageView(*textureImage, vk::Format::eR8G8B8A8Srgb);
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

    GpuBuffer createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties)
    {
        const auto& device = vkContext.device;

        GpuBuffer buffer;

        vk::BufferCreateInfo bufferInfo{
            .size = size, 
            .usage = usage, 
            .sharingMode = vk::SharingMode::eExclusive
        };
        buffer.buffer = vk::raii::Buffer(device, bufferInfo);

        vk::MemoryRequirements memRequirements = buffer.buffer.getMemoryRequirements();
        vk::MemoryAllocateInfo allocInfo{
            .allocationSize = memRequirements.size,
            .memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties)
        };
        buffer.bufferMemory = vk::raii::DeviceMemory(device, allocInfo);
        buffer.buffer.bindMemory(*buffer.bufferMemory, 0);
        buffer.offset = 0;

        return std::move(buffer);
    }

    void copyBuffer(const vk::raii::Buffer& dstBuffer, const vk::raii::Buffer& srcBuffer, vk::DeviceSize size)
    {
        const auto& vulkanContext = vkContext;

        vk::CommandBufferAllocateInfo allocInfo = {
            .commandPool = vulkanContext.commandPool, 
            .level = vk::CommandBufferLevel::ePrimary,
            .commandBufferCount = 1
        };
        vk::raii::CommandBuffer commandCopyBuffer = std::move(vulkanContext.device.allocateCommandBuffers(allocInfo).front());
        commandCopyBuffer.begin({
            .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit
        });

        commandCopyBuffer.copyBuffer(*srcBuffer, *dstBuffer, vk::BufferCopy{0, 0, size});
        
        commandCopyBuffer.end();
        vulkanContext.queue.submit(
            vk::SubmitInfo{
                .commandBufferCount = 1, 
                .pCommandBuffers = &*commandCopyBuffer
            }, 
            nullptr
        );
        vulkanContext.queue.waitIdle();
    }

    vk::raii::CommandBuffer beginSingleTimeCommands()
    {
        auto& commandPool = vkContext.commandPool;
        auto& device = vkContext.device;

        vk::CommandBufferAllocateInfo allocInfo = {
            .commandPool = commandPool, 
            .level = vk::CommandBufferLevel::ePrimary, 
            .commandBufferCount = 1
        };
        vk::raii::CommandBuffer commandBuffer = std::move(vk::raii::CommandBuffers(device, allocInfo).front());

        vk::CommandBufferBeginInfo beginInfo{.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit};
        commandBuffer.begin(beginInfo);

        return std::move(commandBuffer);
    }

    void endSingleTimeCommands(vk::raii::CommandBuffer&& commandBuffer)
    {
        auto& queue = vkContext.queue;

        commandBuffer.end();

        vk::SubmitInfo submitInfo{.commandBufferCount = 1, .pCommandBuffers = &*commandBuffer};
        queue.submit(submitInfo, nullptr);
        queue.waitIdle();
    }

    void copyBuffer2(vk::raii::Buffer &srcBuffer, vk::raii::Buffer &dstBuffer, vk::DeviceSize size)
    {
        vk::raii::CommandBuffer commandCopyBuffer = beginSingleTimeCommands();
        commandCopyBuffer.copyBuffer(*srcBuffer, *dstBuffer, vk::BufferCopy{.size = size});
        endSingleTimeCommands(std::move(commandCopyBuffer));
    }

    void copyBufferToImage(vk::raii::CommandBuffer &commandBuffer, const vk::raii::Buffer &buffer, vk::raii::Image &image, uint32_t width, uint32_t height)
    {
        vk::BufferImageCopy region = {
            .bufferOffset      = 0,
            .bufferRowLength   = 0,
            .bufferImageHeight = 0,
            .imageSubresource  = {
                .aspectMask = vk::ImageAspectFlagBits::eColor, 
                .mipLevel = 0, 
                .baseArrayLayer = 0, 
                .layerCount = 1
            },
            .imageOffset       = {0, 0, 0},
            .imageExtent       = {width, height, 1}
        };

        commandBuffer.copyBufferToImage(buffer, image, vk::ImageLayout::eTransferDstOptimal, region);
    }

    /// @brief Stage 0. Calculate sizes
    /// @return sizes of all verticies and indicies as pair<ver, ind>
    std::pair<vk::DeviceSize, vk::DeviceSize> getSizes(const std::vector<ResourceMesh*>& meshes) const
    {
        vk::DeviceSize verticiesSize = 0;
        vk::DeviceSize indiciesSize = 0;

        for(const auto mesh : meshes)
        {
            const auto meshData = mesh->getMeshData();
            if(!meshData)
            {
                /// @todo Maybe log?
                continue;
            }
            verticiesSize += meshData->getVerticesSize();
            indiciesSize += meshData->getIndicesSize();
        }

        return {verticiesSize, indiciesSize};
    }

    /// Stage 1. Create vertex buffer
    void createVertexBuffer(std::vector<ResourceMesh*>& meshes, vk::DeviceSize bufferSize)
    {
        auto stagingBuffer = createBuffer(
            bufferSize, 
            vk::BufferUsageFlagBits::eTransferSrc, 
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        );

        auto dataStaging = static_cast<uint8_t*>(stagingBuffer.bufferMemory.mapMemory(0, bufferSize));

        vk::DeviceSize offsetBytes = 0;
        for(auto mesh : meshes)
        {
            const auto meshData = mesh->getMeshData();
            if(!meshData)
            {
                continue;
            }

            auto& vertices =  meshData->vertices;
            auto verticesSizeBytes = meshData->getVerticesSize();
            memcpy(dataStaging + offsetBytes, vertices.data(), verticesSizeBytes);

            mesh->setVerticesLocation(
                offsetBytes, 
                offsetBytes / sizeof(Vertex), 
                sizeof(Vertex),
                verticesSizeBytes,
                verticesSizeBytes / sizeof(Vertex)
            );
            offsetBytes += verticesSizeBytes;
        }
        
        stagingBuffer.bufferMemory.unmapMemory();

        vertexBuffer = createBuffer(
            bufferSize, 
            vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst, 
            vk::MemoryPropertyFlagBits::eDeviceLocal
        );

        copyBuffer(vertexBuffer.buffer, stagingBuffer.buffer, bufferSize);
        vertexBuffer.count = static_cast<uint32_t>(offsetBytes);
    }

    /// Stage 2. Create index buffer
    void createIndexBuffer(std::vector<ResourceMesh*>& meshes, vk::DeviceSize bufferSize)
    {
        auto stagingBuffer = createBuffer(
            bufferSize, 
            vk::BufferUsageFlagBits::eTransferSrc, 
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        );

        auto dataStaging = static_cast<uint8_t*>(stagingBuffer.bufferMemory.mapMemory(0, bufferSize));

        vk::DeviceSize offsetBytes = 0;
        for(auto mesh : meshes)
        {
            const auto meshData = mesh->getMeshData();
            if(!meshData)
            {
                continue;
            }

            auto& indices = meshData->indices;
            auto indicesSizeBytes = meshData->getIndicesSize();
            memcpy(dataStaging + offsetBytes, indices.data(), indicesSizeBytes);

            mesh->setIndicesLocation(
                offsetBytes,
                offsetBytes / sizeof(uint32_t),
                sizeof(uint32_t),
                indicesSizeBytes,
                indicesSizeBytes / sizeof(uint32_t)
            );
            offsetBytes += indicesSizeBytes;
        }
        
        stagingBuffer.bufferMemory.unmapMemory();

        indexBuffer = createBuffer(
            bufferSize, 
            vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst, 
            vk::MemoryPropertyFlagBits::eDeviceLocal
        );

        copyBuffer(indexBuffer.buffer, stagingBuffer.buffer, bufferSize);
        indexBuffer.count = static_cast<uint32_t>(offsetBytes);
    }
};
