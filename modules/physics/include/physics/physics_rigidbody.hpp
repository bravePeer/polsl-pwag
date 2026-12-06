#pragma once
#include "component/component.hpp"
#include <glm/glm.hpp>

class ComponentRigidbody : public Component
{
public:
    ComponentRigidbody(float inverseMass, bool useGravity)
    : inverseMass(inverseMass), useGravity(useGravity)
    { }

    float getInverseMass() const
    {
        return inverseMass;
    }

    glm::vec3 getForce() const
    {
        return forceAccumulator;
    }

    void setInverseMass(float newMass)
    {
        inverseMass = newMass;
    }

    bool isUseGravity() const
    {
        return useGravity;
    }

    void addForce(glm::vec3 force)
    {
        forceAccumulator += force;
    }

    void resetForce()
    {
        forceAccumulator = glm::vec3{0.0f};
    }

    void setVelocity(glm::vec3 vel)
    {
        velocity = vel;
    }

    glm::vec3 getVelocity() const
    {
        return velocity;
    }

    void addVelocity(glm::vec3 vel)
    {
        velocity += vel;
    }

    glm::vec3 getAcceleration() const
    {
        return forceAccumulator * inverseMass;
    }

private:
    float inverseMass = 1 / 100.f; // 1 / kg
    glm::vec3 velocity{0.f};

    glm::vec3 forceAccumulator{0.f};

    bool useGravity = false;
};