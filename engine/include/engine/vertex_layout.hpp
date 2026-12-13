#pragma once
#include <vulkan/vulkan_raii.hpp>
#include <array>
#include <cstddef>
#include <glm/glm.hpp>
#include "resource/vertex.hpp"

static_assert(sizeof(Vertex) == 2 * sizeof(glm::vec3) + sizeof(glm::vec2));

inline const std::array<vk::VertexInputBindingDescription, 1>& getBindingDescriptions()
{
    static const std::array<vk::VertexInputBindingDescription, 1> data {{
        {
            .binding = 0,
            .stride = sizeof(Vertex),
            .inputRate = vk::VertexInputRate::eVertex
        }
    }};
    return data;
}

inline const std::array<vk::VertexInputAttributeDescription, 3>& getAttributeDescriptions()
{
    static const std::array<vk::VertexInputAttributeDescription, 3> data {{
        {
            .location = 0,
            .binding = 0,
            .format = vk::Format::eR32G32B32Sfloat,
            .offset = offsetof(Vertex, pos)
        },
        {
            .location = 1,
            .binding = 0,
            .format = vk::Format::eR32G32B32Sfloat,
            .offset = offsetof(Vertex, normal)
        },
        {
            .location = 2,
            .binding = 0,
            .format = vk::Format::eR32G32Sfloat,
            .offset = offsetof(Vertex, texCoord)
        }
    }};
    return data;
}