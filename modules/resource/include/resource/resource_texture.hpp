#pragma once
#include "resource/resource.hpp"
#include <string>
#include <vector>
#include <fstream>
#include <array>
#include <cstdint>
#include "resource/resource_texture_pixel.hpp"

class ResourceTexture : public Resource
{
public:
    /// @brief Create texture 1x1 with specific color
    /// @param nameId 
    /// @param imageColor 
    explicit ResourceTexture(const std::string& nameId, ResourceTexturePixel pixel)
    : Resource(nameId), path(""), width(1), height(1), maxValue(255)
    { 
        textureData.push_back(pixel);
    }

    explicit ResourceTexture(const std::string& nameId, ResourceTextureData textureData)
    : Resource(nameId), path(""), width(textureData.width), height(textureData.height), maxValue(textureData.maxValue), textureData(std::move(textureData.pixels))
    { }

    static std::string_view getClassName()
    {
        return "ResourceTexture";
    }

    uint32_t getWidth() const
    {
        return width;
    }

    uint32_t getHeight() const
    {
        return height;
    }

    uint32_t getSizePerPixel() const
    {
        return sizeof(ResourceTexturePixel);
    }

    uint64_t getSize() const
    {
        return static_cast<uint64_t>(width) * height * sizeof(ResourceTexturePixel);
    }

    std::vector<ResourceTexturePixel>& getData()
    {
        return textureData;
    }

    uint32_t getIndex() const
    {
        return index;
    }

    void setIndex(uint32_t newIndex)
    {
        index = newIndex;
    }

private:
    std::string path;
    uint32_t width;
    uint32_t height;
    uint32_t maxValue;
    uint32_t index = -1;

    std::vector<ResourceTexturePixel> textureData;

    /// @brief Simple PPM, P6 loader
    /// @return 
    bool doLoad() override
    {

        return true;
    }

    void doUnload() override
    {
        textureData.clear();
    }
};
