#pragma once
#include <variant>
#include <glm/glm.hpp>
#include "component/component.hpp"
#include "physics/physics_collision_shapes.hpp"

class ComponentCollider : public Component
{
public:
    explicit ComponentCollider(CollisionShape shape)
    : shape(shape)
    { }

    CollisionShape& getShape()
    {
        return shape;
    }

    void setTrigger(bool trigger)
    {
        isTrigger = trigger;
    }

    void setRestitution(float newRestitution)
    {
        restitution = newRestitution;
    }

    float getRestitution()
    {
        return restitution;
    }

private:
    CollisionShape shape;

    bool isTrigger = false;
    float restitution = 0.5f;

};