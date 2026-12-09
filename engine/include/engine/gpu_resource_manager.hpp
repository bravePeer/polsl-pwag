#pragma once
#include <vulkan/vulkan_raii.hpp>
#include <cstdint>
#include <functional>
#include "resource/resource_mesh.hpp"
#include "resource/resource_texture.hpp"
#include <vector>
#include "engine/gpu_buffer.hpp"
#include "engine/immediate_commands.hpp"
#include "engine/gpu_allocator.hpp"
#include "engine/vulkan_device.hpp"
#include "logger/logger_log_module.hpp"
#include "engine/ubo.hpp"

inline constexpr LogModule logGpuResourceManager{"GpuResourceManager"};

/// @brief Loads resources to GPU memory
class GpuResourceManager
{
public:
    explicit GpuResourceManager(VulkanDevice& vkDevice, GpuAllocator& gpuAllocator, ImmediateCommands& immediateCommands)
    : vkDevice(vkDevice), gpuAllocator(gpuAllocator), immediateCommands(immediateCommands)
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

        auto stagingBuffer = gpuAllocator.createBuffer(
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
            
            std::tie(gpuImage.image, gpuImage.imageMemory) = gpuAllocator.createImage(texture->getWidth(),
                texture->getHeight(),
                vk::Format::eR8G8B8A8Srgb,
                vk::ImageTiling::eOptimal,
                vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled,
                vk::MemoryPropertyFlagBits::eDeviceLocal
            );
        
            immediateCommands.singleTimeCommands([&](vk::raii::CommandBuffer& commandBuffer){
                immediateCommands.transitionImageLayout(commandBuffer, gpuImage.image, vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal);
                copyBufferToImage(commandBuffer, stagingBuffer.buffer, gpuImage.image, texture->getWidth(), texture->getHeight());
                immediateCommands.transitionImageLayout(commandBuffer, gpuImage.image, vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eShaderReadOnlyOptimal);
            });
            
            gpuImage.imageView = immediateCommands.createImageView(*gpuImage.image, vk::Format::eR8G8B8A8Srgb, vk::ImageAspectFlagBits::eColor);
        }
        stagingBuffer.bufferMemory.unmapMemory();
    }

    void loadMaterials(std::vector<ResourceMaterial*>& materials)
    {
        if(materials.empty())
        {
            logGpuResourceManager.info("Nothing to load");
            return;
        }
        std::vector<UboMaterial> gpuMaterials;
        gpuMaterials.reserve(materials.size());

        for(uint32_t i = 0; i < static_cast<uint32_t>(materials.size()); i++)
        {
            materials[i]->setIndex(i);
            gpuMaterials.push_back(UboMaterial{
                .colorDiffuse = materials[i]->getColorDiffuse(),
                .colorSpecular = materials[i]->getColorSpecular(),
                .colorShiness = materials[i]->getColorShiness(),
                .colorAmbient = materials[i]->getColorAmbient(),
                .padding = 0.f
            });
        }

        vk::DeviceSize bufferSize = static_cast<vk::DeviceSize>(gpuMaterials.size() * sizeof(UboMaterial));

        auto stagingBuffer = gpuAllocator.createBuffer(bufferSize,
            vk::BufferUsageFlagBits::eTransferSrc, 
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        );

        auto dataStaging = static_cast<uint8_t*>(stagingBuffer.bufferMemory.mapMemory(0, bufferSize));
        memcpy(dataStaging, &gpuMaterials[0], bufferSize);
        stagingBuffer.bufferMemory.unmapMemory();

        materialBuffer = gpuAllocator.createBuffer(bufferSize,
            vk::BufferUsageFlagBits::eStorageBuffer | vk::BufferUsageFlagBits::eTransferDst,
            vk::MemoryPropertyFlagBits::eDeviceLocal
        );

        copyBuffer(materialBuffer.buffer, stagingBuffer.buffer, bufferSize);
    }

    const std::vector<GpuImage>& getTextureImage() const
    {
        return gpuImages;
    }

    const GpuBuffer& getMaterialBuffer() const
    {
        return materialBuffer;
    }

private:
    VulkanDevice& vkDevice;
    GpuAllocator& gpuAllocator;
    ImmediateCommands& immediateCommands;

    /// Resource GPU storage
    GpuBuffer vertexBuffer;
    GpuBuffer indexBuffer;
    std::vector<GpuImage> gpuImages;
    GpuBuffer materialBuffer;

    void createTextureImageView()
    {
        // vkContext.textureImageView = createImageView(*textureImage, vk::Format::eR8G8B8A8Srgb);
    }

    void copyBuffer(const vk::raii::Buffer& dstBuffer, const vk::raii::Buffer& srcBuffer, vk::DeviceSize size)
    {
        immediateCommands.singleTimeCommands([&](const vk::raii::CommandBuffer& cmd){
            cmd.copyBuffer(*srcBuffer, *dstBuffer, vk::BufferCopy{0, 0, size});
        });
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
        auto stagingBuffer = gpuAllocator.createBuffer(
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

        vertexBuffer = gpuAllocator.createBuffer(
            bufferSize, 
            vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst, 
            vk::MemoryPropertyFlagBits::eDeviceLocal
        );

        copyBuffer(vertexBuffer.buffer, stagingBuffer.buffer, bufferSize);
    }

    /// Stage 2. Create index buffer
    void createIndexBuffer(std::vector<ResourceMesh*>& meshes, vk::DeviceSize bufferSize)
    {
        auto stagingBuffer = gpuAllocator.createBuffer(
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

        indexBuffer = gpuAllocator.createBuffer(
            bufferSize, 
            vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst, 
            vk::MemoryPropertyFlagBits::eDeviceLocal
        );

        copyBuffer(indexBuffer.buffer, stagingBuffer.buffer, bufferSize);
    }
};
