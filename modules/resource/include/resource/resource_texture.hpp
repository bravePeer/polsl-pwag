#pragma once
#include "resource/resource.hpp"
#include <string>
#include <vector>
#include <fstream>
#include <array>
#include <cstdint>

class ResourceTexture : public Resource
{
public:
    struct ResourceTexturePixel
    {
        ResourceTexturePixel(uint8_t r, uint8_t g, uint8_t b)
        : red(r), green(g), blue(b)
        { }

        uint8_t red = 0;
        uint8_t green = 0;
        uint8_t blue = 0;
        uint8_t alpha = 255;
    };

    explicit ResourceTexture(const std::string& nameId, const std::string& path)
    : Resource(nameId), path(path)
    { }

    /// @brief Create texture 1x1 with specific color
    /// @param nameId 
    /// @param imageColor 
    explicit ResourceTexture(const std::string& nameId, ResourceTexturePixel pixel)
    : Resource(nameId), path(""), width(1), height(1), maxValue(255), needFileLoad(false)
    { 
        textureData.push_back(pixel);
    }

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
    bool needFileLoad = true;
    uint32_t index = -1;

    std::vector<ResourceTexturePixel> textureData;

    static void skipLine(std::fstream& file)
    {
        do
        {
            char buf = 0;
            file.read(&buf, 1);
            if(buf == '\n')
            {
                return;
            }
        }while(!file.eof());
    }

    static uint32_t readValue(const char firstVal, std::fstream& file)
    {
        uint32_t value = firstVal - '0';
        char buf;
        while(file.read(&buf, 1) && buf >= '0' && buf <= '9')
        {
            value = value * 10 + (buf - '0');
        }
        return value;
    }

    /// @brief Simple PPM, P6 loader
    /// @return 
    bool doLoad() override
    {
        if(!needFileLoad)
        {
            return true;
        }
        std::fstream file(path, std::ios::in | std::ios::binary);
        if(!file)
        {
            /// @todo maybe log?
            throw std::runtime_error("Texture file not exists!");
            return false;
        }

        std::array<char, 3> buf;
        file.read(buf.data(), 2);
        if(!((buf[0] == 'P') && (buf[1] == '6')))
        {
            /// @todo add log
            return false;
        }

        constexpr uint32_t flagValueStarted = 1;
        uint32_t flags = 0;
        
        do
        {
            char bbuf = 0;
            file.read(&bbuf, 1);
            if(bbuf == '#')
            {
                skipLine(file);
            }
            else if(bbuf >= '0' && bbuf <= '9')
            {
                // 01  11  101
                flags |= flagValueStarted;
                if(flags == 1)
                {
                    width = readValue(bbuf, file);
                    flags += 2;
                }
                else if(flags == 3)
                {
                    height = readValue(bbuf, file);
                    flags += 2;
                }
                else if(flags == 5)
                {
                    maxValue = readValue(bbuf, file);
                    break;
                }
            }

            if(file.eof())
            {
                return false;
            }
        }while(true);

        if(maxValue == 0 || maxValue > 255 || height == 0 || width == 0)
        {
            /// @todo Add info Not supported by me
            return false;
        }

        const size_t pixelCount = width * height;
        textureData.reserve(pixelCount);
        for(size_t i = 0; i < pixelCount; i++)
        {
            if(!file.read(buf.data(), 3))
            {
                /// @todo Add info error while loading
                textureData.clear();
                return false;
            }

            textureData.emplace_back(buf[0], buf[1], buf[2]);
        }
        
        file.close();
        return true;
    }

    void doUnload() override
    {
        textureData.clear();
    }
};
