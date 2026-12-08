#pragma once
#include "component/component.hpp"
#include "physics/physics_collision_shapes.hpp"

class ComponentCollider : public Component
{
public:
    explicit ComponentCollider(CollisionShape shape)
    : shape(shape)
    { }

    const CollisionShape& getShape() const
    {
        return shape;
    }

    void setIsTrigger(bool trigger)
    {
        isTrigger = trigger;
    }

    bool getIsTrigger() const
    {
        return isTrigger;
    }

    void setRestitution(float newRestitution)
    {
        restitution = newRestitution;
    }

    float getRestitution() const
    {
        return restitution;
    }

    void setFriction(float newFriction)
    {
        friction = newFriction;
    }

    float getFriction() const
    {
        return friction;
    }

private:
    CollisionShape shape;
    bool isTrigger = false;
    float restitution = 0.5f;
    float friction = 0.3f;
};