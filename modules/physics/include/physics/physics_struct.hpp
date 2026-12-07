#pragma once
#include "component/component_transform.hpp"
#include "physics/physics_collider.hpp"
#include "physics/physics_rigidbody.hpp"
#include <glm/glm.hpp>
#include "component/entity.hpp"

struct PhysicsObject
{
    Entity* entity;
    ComponentTransform* transform;
    ComponentCollider* collider;
    ComponentRigidbody* rigidbody;
};

struct CollidingObjects
{
    Entity* entityA;
    Entity* entityB;
    glm::vec3 normal;
};