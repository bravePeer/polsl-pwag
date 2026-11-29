#pragma once
#include <vulkan/vulkan_raii.hpp>
#include <array>
#include <cstddef>

static_assert(sizeof(Vertex) == 2 * sizeof(glm::vec3) + sizeof(glm::vec2));

inline vk::VertexInputBindingDescription getBindingDescription()
{
    return {
        .binding = 0,
        .stride = sizeof(Vertex),
        .inputRate = vk::VertexInputRate::eVertex
    };
}

inline std::array<vk::VertexInputAttributeDescription, 3> getAttributeDescriptions()
{
    return {{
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
            .offset = offsetof(Vertex, color)
        },
        {
            .location = 2,
            .binding = 0,
            .format = vk::Format::eR32G32Sfloat,
            .offset = offsetof(Vertex, texCoord)
        }
    }};
}