#pragma once
#include "resource/resource_mesh.hpp"

#include <cmath>
#include <cstdint>
#include <numbers>

// Cuboid centered at (0,0,0).
// length -> X axis, height -> Y axis, width -> Z axis.
// 24 vertices (4 per face) so each face can have its own normal and UVs (sharp edges).
// Triangles are counter-clockwise when the face is viewed from outside.
inline ResourceMesh::ResourceMeshData createCube(float length, float width, float height)
{
    const float x = length * 0.5f;
    const float y = height * 0.5f;
    const float z = width  * 0.5f;

    const glm::vec3 front { 0.0f,  0.0f,  1.0f};
    const glm::vec3 back  { 0.0f,  0.0f, -1.0f};
    const glm::vec3 left  {-1.0f,  0.0f,  0.0f};
    const glm::vec3 right { 1.0f,  0.0f,  0.0f};
    const glm::vec3 top   { 0.0f,  1.0f,  0.0f};
    const glm::vec3 bottom{ 0.0f, -1.0f,  0.0f};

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
            {{-x, -y,  z}, front, bl},
            {{ x, -y,  z}, front, br},
            {{ x,  y,  z}, front, tr},
            {{-x,  y,  z}, front, tl},
            // Back (-Z)
            {{ x, -y, -z}, back, bl},
            {{-x, -y, -z}, back, br},
            {{-x,  y, -z}, back, tr},
            {{ x,  y, -z}, back, tl},
            // Left (-X)
            {{-x, -y, -z}, left, bl},
            {{-x, -y,  z}, left, br},
            {{-x,  y,  z}, left, tr},
            {{-x,  y, -z}, left, tl},
            // Right (+X)
            {{ x, -y,  z}, right, bl},
            {{ x, -y, -z}, right, br},
            {{ x,  y, -z}, right, tr},
            {{ x,  y,  z}, right, tl},
            // Top (+Y)
            {{-x,  y,  z}, top, bl},
            {{ x,  y,  z}, top, br},
            {{ x,  y, -z}, top, tr},
            {{-x,  y, -z}, top, tl},
            // Bottom (-Y)
            {{-x, -y, -z}, bottom, bl},
            {{ x, -y, -z}, bottom, br},
            {{ x, -y,  z}, bottom, tr},
            {{-x, -y,  z}, bottom, tl},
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
// Each side triangle has its own 3 vertices. Ring vertices get the smooth side normal at their angle,
// the apex gets the normal at the middle of its segment (the apex has no single well-defined normal).
// The base is a triangle fan around a center vertex, with a flat -Y normal (sharp edge at the rim).
// Triangles are counter-clockwise when viewed from outside.
inline ResourceMesh::ResourceMeshData createCone(float radius, float height, uint32_t segments = 32)
{
    if (segments < 3)
        segments = 3;

    const float y = height * 0.5f;
    const float step = 2.0f * std::numbers::pi_v<float> / static_cast<float>(segments);

    const glm::vec3 baseNormal{0.0f, -1.0f, 0.0f};

    // Point on the ring: angle 0 -> +Z, increasing angle -> towards +X.
    auto ringPoint = [&](uint32_t i, float py) {
        const float a = step * static_cast<float>(i % segments);
        return glm::vec3{radius * std::sin(a), py, radius * std::cos(a)};
    };

    // Side normal at angle a: perpendicular to the slant line, i.e. (height * dir, radius) normalized,
    // where dir is the horizontal direction (sin a, 0, cos a).
    auto sideNormal = [&](float a) {
        return glm::normalize(glm::vec3{height * std::sin(a), radius, height * std::cos(a)});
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
        const glm::vec3 n0   = sideNormal(step * static_cast<float>(i));
        const glm::vec3 n1   = sideNormal(step * static_cast<float>(i + 1));
        const glm::vec3 nMid = sideNormal(step * (static_cast<float>(i) + 0.5f));

        // Side UV: texture wrapped around the cone once (u along the circumference,
        // v = 1 at the base, v = 0 at the apex). Not using % so the last segment ends at u = 1.
        const float u0   = static_cast<float>(i)     / static_cast<float>(segments);
        const float u1   = static_cast<float>(i + 1) / static_cast<float>(segments);
        const float uMid = (u0 + u1) * 0.5f;

        const auto first = static_cast<uint32_t>(data.vertices.size());
        data.vertices.push_back({ringPoint(i,     -y), n0,   {u0,   1.0f}});
        data.vertices.push_back({ringPoint(i + 1, -y), n1,   {u1,   1.0f}});
        data.vertices.push_back({{0.0f, y, 0.0f},      nMid, {uMid, 0.0f}}); // apex

        data.indices.insert(data.indices.end(), {first, first + 1, first + 2});
    }

    // Base (-Y)
    const auto center = static_cast<uint32_t>(data.vertices.size());
    data.vertices.push_back({{0.0f, -y, 0.0f}, baseNormal, {0.5f, 0.5f}});
    for (uint32_t i = 0; i < segments; ++i)
        data.vertices.push_back({ringPoint(i, -y), baseNormal, baseUV(i)});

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
// The normal of a sphere vertex is just its direction from the center (smooth shading).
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
            data.vertices.push_back({radius * normal, normal, {u, v}});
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
