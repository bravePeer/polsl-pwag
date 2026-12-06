#pragma once
#include "resource/resource_mesh.hpp"

#include <cmath>
#include <cstdint>
#include <numbers>

// Cuboid centered at (0,0,0).
// length -> X axis, height -> Y axis, width -> Z axis.
// 24 vertices (4 per face) so each face can have its own color (and later normals/UVs).
// Triangles are counter-clockwise when the face is viewed from outside.
inline ResourceMesh::ResourceMeshData createCube(float length, float width, float height)
{
    const float x = length * 0.5f;
    const float y = height * 0.5f;
    const float z = width  * 0.5f;

    const glm::vec3 red    {1.0f, 0.0f, 0.0f};
    const glm::vec3 green  {0.0f, 1.0f, 0.0f};
    const glm::vec3 blue   {0.0f, 0.0f, 1.0f};
    const glm::vec3 yellow {1.0f, 1.0f, 0.0f};
    const glm::vec3 cyan   {0.0f, 1.0f, 1.0f};
    const glm::vec3 magenta{1.0f, 0.0f, 1.0f};

    // Every face lists its vertices as: bottom-left, bottom-right, top-right, top-left
    // (as seen from outside), so each face gets the whole texture.
    // Vulkan samples images with (0,0) in the top-left corner, hence v = 1 at the bottom.
    const glm::vec2 bl{0.0f, 1.0f};
    const glm::vec2 br{1.0f, 1.0f};
    const glm::vec2 tr{1.0f, 0.0f};
    const glm::vec2 tl{0.0f, 0.0f};

    return ResourceMesh::ResourceMeshData{
        .vertices = {
            // Front (+Z)
            {{-x, -y,  z}, red, bl},
            {{ x, -y,  z}, red, br},
            {{ x,  y,  z}, red, tr},
            {{-x,  y,  z}, red, tl},
            // Back (-Z)
            {{ x, -y, -z}, green, bl},
            {{-x, -y, -z}, green, br},
            {{-x,  y, -z}, green, tr},
            {{ x,  y, -z}, green, tl},
            // Left (-X)
            {{-x, -y, -z}, blue, bl},
            {{-x, -y,  z}, blue, br},
            {{-x,  y,  z}, blue, tr},
            {{-x,  y, -z}, blue, tl},
            // Right (+X)
            {{ x, -y,  z}, yellow, bl},
            {{ x, -y, -z}, yellow, br},
            {{ x,  y, -z}, yellow, tr},
            {{ x,  y,  z}, yellow, tl},
            // Top (+Y)
            {{-x,  y,  z}, cyan, bl},
            {{ x,  y,  z}, cyan, br},
            {{ x,  y, -z}, cyan, tr},
            {{-x,  y, -z}, cyan, tl},
            // Bottom (-Y)
            {{-x, -y, -z}, magenta, bl},
            {{ x, -y, -z}, magenta, br},
            {{ x, -y,  z}, magenta, tr},
            {{-x, -y,  z}, magenta, tl},
        },
        .indices = {
             0,  1,  2,   2,  3,  0, // front
             4,  5,  6,   6,  7,  4, // back
             8,  9, 10,  10, 11,  8, // left
            12, 13, 14,  14, 15, 12, // right
            16, 17, 18,  18, 19, 16, // top
            20, 21, 22,  22, 23, 20, // bottom
        }
    };
}

// Cone centered at (0,0,0), axis along Y.
// Base (circle of given radius) at y = -height/2, apex at y = +height/2.
// segments -> number of sides approximating the circle (min 3).
// Each side triangle has its own 3 vertices so it can have its own color (flat look, like the cube faces).
// The base is a triangle fan around a center vertex.
// Triangles are counter-clockwise when viewed from outside.
inline ResourceMesh::ResourceMeshData createCone(float radius, float height, uint32_t segments = 32)
{
    if (segments < 3)
        segments = 3;

    const float y = height * 0.5f;
    const float step = 2.0f * std::numbers::pi_v<float> / static_cast<float>(segments);

    const glm::vec3 baseColor{1.0f, 0.0f, 1.0f}; // magenta

    // Point on the ring: angle 0 -> +Z, increasing angle -> towards +X.
    auto ringPoint = [&](uint32_t i, float py) {
        const float a = step * static_cast<float>(i % segments);
        return glm::vec3{radius * std::sin(a), py, radius * std::cos(a)};
    };

    // Base UV: the circle inscribed in the texture, as seen from below (+Z at the top of the image).
    auto baseUV = [&](uint32_t i) {
        const float a = step * static_cast<float>(i % segments);
        return glm::vec2{0.5f + 0.5f * std::sin(a), 0.5f - 0.5f * std::cos(a)};
    };

    ResourceMesh::ResourceMeshData data;
    data.vertices.reserve(segments * 3 + 1 + segments);
    data.indices.reserve(segments * 3 * 2);

    // Sides
    for (uint32_t i = 0; i < segments; ++i)
    {
        const float mid = step * (static_cast<float>(i) + 0.5f);
        const glm::vec3 color{
            0.5f + 0.5f * std::cos(mid),
            0.5f + 0.5f * std::sin(mid),
            0.5f - 0.5f * std::cos(mid),
        };

        // Side UV: texture wrapped around the cone once (u along the circumference,
        // v = 1 at the base, v = 0 at the apex). Not using % so the last segment ends at u = 1.
        const float u0   = static_cast<float>(i)     / static_cast<float>(segments);
        const float u1   = static_cast<float>(i + 1) / static_cast<float>(segments);
        const float uMid = (u0 + u1) * 0.5f;

        const auto first = static_cast<uint32_t>(data.vertices.size());
        data.vertices.push_back({ringPoint(i,     -y), color, {u0,   1.0f}});
        data.vertices.push_back({ringPoint(i + 1, -y), color, {u1,   1.0f}});
        data.vertices.push_back({{0.0f, y, 0.0f},      color, {uMid, 0.0f}}); // apex

        data.indices.insert(data.indices.end(), {first, first + 1, first + 2});
    }

    // Base (-Y)
    const auto center = static_cast<uint32_t>(data.vertices.size());
    data.vertices.push_back({{0.0f, -y, 0.0f}, baseColor, {0.5f, 0.5f}});
    for (uint32_t i = 0; i < segments; ++i)
        data.vertices.push_back({ringPoint(i, -y), baseColor, baseUV(i)});

    for (uint32_t i = 0; i < segments; ++i)
    {
        const uint32_t current = center + 1 + i;
        const uint32_t next    = center + 1 + (i + 1) % segments;
        data.indices.insert(data.indices.end(), {center, next, current});
    }

    return data;
}

// UV sphere centered at (0,0,0).
// stacks -> rings from the top pole (+Y) to the bottom pole (-Y) (min 2),
// slices -> segments around the Y axis (min 3).
// The seam column is duplicated (slices + 1 vertices per ring) so u can go from 0 to 1
// without the texture wrapping back across the last segment.
// Vertex color is derived from the normal (smooth look, handy for debugging).
// Triangles are counter-clockwise when viewed from outside.
inline ResourceMesh::ResourceMeshData createSphere(float radius, uint32_t slices = 32, uint32_t stacks = 16)
{
    if (slices < 3)
        slices = 3;
    if (stacks < 2)
        stacks = 2;

    const float pi = std::numbers::pi_v<float>;

    ResourceMesh::ResourceMeshData data;
    data.vertices.reserve((stacks + 1) * (slices + 1));
    data.indices.reserve(stacks * slices * 6);

    for (uint32_t i = 0; i <= stacks; ++i)
    {
        // v = 0 at the top pole, v = 1 at the bottom (Vulkan: (0,0) is the top-left of the image).
        const float v   = static_cast<float>(i) / static_cast<float>(stacks);
        const float phi = v * pi; // polar angle measured from +Y

        for (uint32_t j = 0; j <= slices; ++j)
        {
            // Same convention as the cone: angle 0 -> +Z, increasing angle -> towards +X.
            const float u = static_cast<float>(j) / static_cast<float>(slices);
            const float a = u * 2.0f * pi;

            const glm::vec3 normal{
                std::sin(phi) * std::sin(a),
                std::cos(phi),
                std::sin(phi) * std::cos(a),
            };
            const glm::vec3 color = 0.5f + 0.5f * normal;

            data.vertices.push_back({radius * normal, color, {u, v}});
        }
    }

    auto index = [&](uint32_t i, uint32_t j) { return i * (slices + 1) + j; };

    for (uint32_t i = 0; i < stacks; ++i)
    {
        for (uint32_t j = 0; j < slices; ++j)
        {
            const uint32_t tl = index(i,     j);
            const uint32_t tr = index(i,     j + 1);
            const uint32_t bl = index(i + 1, j);
            const uint32_t br = index(i + 1, j + 1);

            // In the last ring bl and br are both the bottom pole -> that triangle would be degenerate.
            if (i != stacks - 1)
                data.indices.insert(data.indices.end(), {bl, br, tr});
            // In the first ring tl and tr are both the top pole -> that triangle would be degenerate.
            if (i != 0)
                data.indices.insert(data.indices.end(), {tr, tl, bl});
        }
    }

    return data;
}
