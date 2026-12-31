#pragma once
#include <string>
#include <vector>
#include <fstream>
#include <array>
#include <cstdint>
#include <stdexcept>
#include "resource/parser/utils.hpp"
#include "resource/resource_texture_pixel.hpp"

class ParserPpm
{
public:
    explicit ParserPpm(const std::string& path)
    : path(path)
    {
        parse();
    }

    void parse()
    {
        std::fstream file(path, std::ios::in | std::ios::binary);
        if(!file)
        {
            /// @todo maybe log?
            throw std::runtime_error("Texture file not exists!");
        }

        std::array<char, 3> buf;
        file.read(buf.data(), 2);
        if(!((buf[0] == 'P') && (buf[1] == '6')))
        {
            /// @todo add log
            throw std::runtime_error("error");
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
                    textureData.width = readValue(bbuf, file);
                    flags += 2;
                }
                else if(flags == 3)
                {
                    textureData.height = readValue(bbuf, file);
                    flags += 2;
                }
                else if(flags == 5)
                {
                    textureData.maxValue = readValue(bbuf, file);
                    break;
                }
            }

            if(file.eof())
            {
                throw std::runtime_error("error");
            }
        }while(true);

        if(textureData.maxValue == 0 || textureData.maxValue > 255 || textureData.height == 0 || textureData.width == 0)
        {
            /// @todo Add info Not supported by me
            throw std::runtime_error("error");
        }

        const size_t pixelCount = textureData.width * textureData.height;
        textureData.pixels.reserve(pixelCount);
        for(size_t i = 0; i < pixelCount; i++)
        {
            if(!file.read(buf.data(), 3))
            {
                /// @todo Add info error while loading
                textureData.pixels.clear();
                throw std::runtime_error("error");
            }

            textureData.pixels.emplace_back(buf[0], buf[1], buf[2]);
        }
        
        file.close();
    }

    ResourceTextureData takeImageData()
    {
        return std::move(textureData);
    }

private:
    std::string path;
    ResourceTextureData textureData;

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
};