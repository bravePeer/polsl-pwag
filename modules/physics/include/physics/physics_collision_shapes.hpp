#pragma once
#include <variant>
#include <glm/glm.hpp>

struct CollisionShapeBox
{
    glm::vec3 halfExtent;
};

struct CollisionShapeSphere
{
    float radius;
};

struct CollisionShapeCapsule
{
    float radius;
    float height;
};

struct CollisionShapePlane
{
    glm::vec3 normal;
    float distance;
};

using CollisionShape = std::variant<CollisionShapePlane, CollisionShapeSphere>; // CollisionShapeBox, CollisionShapeCapsule
