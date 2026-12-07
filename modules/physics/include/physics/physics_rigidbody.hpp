#pragma once
#include "component/component.hpp"
#include <glm/glm.hpp>
#include <cmath>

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

    float getDamping() const
    {
        return damping;
    }

    void applyImpulse(glm::vec3 impulse)
    {
        velocity += impulse * inverseMass;
    }

    bool isStatic() const
    {
        return inverseMass == 0.f;
    }

    void addAngularAcceleration(glm::vec3 acceleration)
    {
        angularAccumulator += acceleration;
    }

    glm::vec3 getAngularVelocity() const
    {
        return angularVelocity;
    }

    void integrateVelocity(glm::vec3 gravity, float deltaTime)
    {
        glm::vec3 acceleration = forceAccumulator * inverseMass;
        if(useGravity)
        {
            acceleration += gravity;
        }

        velocity += acceleration * deltaTime;
        velocity *= std::exp(-damping * deltaTime);
        resetForce();
    }

    void integrateAngularVelocity(float deltaTime)
    {
        angularVelocity += angularAccumulator * deltaTime;
        angularVelocity *= std::exp(-angularDamping * deltaTime);
        angularAccumulator = glm::vec3{0.f};
    }

private:
    float inverseMass = 1 / 100.f; // 1 / kg
    glm::vec3 velocity{0.f};
    glm::vec3 angularVelocity{0.f};

    glm::vec3 forceAccumulator{0.f};
    glm::vec3 angularAccumulator{0.f};

    bool useGravity = false;
    float damping = 0.05f;
    float angularDamping = 2.f;
};