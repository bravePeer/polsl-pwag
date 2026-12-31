#pragma once
#include <cstdint>
#include <vector>

struct ResourceTexturePixel
{
    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;
    uint8_t alpha = 255;
};

struct ResourceTextureData
{
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t maxValue = 0;
    std::vector<ResourceTexturePixel> pixels;
};
