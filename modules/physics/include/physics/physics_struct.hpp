#pragma once
#include "component/component_transform.hpp"
#include "physics/physics_collider.hpp"
#include "physics/physics_rigidbody.hpp"

struct PhysicsObject
{
    ComponentTransform* transform;
    ComponentCollider* collider;
    ComponentRigidbody* rigidbody;
};