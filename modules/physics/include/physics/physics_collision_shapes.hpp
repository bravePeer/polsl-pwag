#pragma once
#include <variant>
#include <glm/glm.hpp>

struct CollisionShapeBox
{
    glm::vec3 halfExtent = glm::vec3{0.f};
};

struct CollisionShapeSphere
{
    float radius = 0.f;
};

struct CollisionShapeCapsule
{
    float radius = 0.f;
    float height = 0.f;
};

struct CollisionShapePlane
{
    glm::vec3 normal = glm::vec3{0.f, 1.f, 0.f};
    float distance = 0.f;
};

using CollisionShape = std::variant<CollisionShapePlane, CollisionShapeSphere>; // CollisionShapeBox, CollisionShapeCapsule
