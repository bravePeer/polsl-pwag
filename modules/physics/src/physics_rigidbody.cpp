#include "physics/physics_rigidbody.hpp"
#include <cmath>

void ComponentRigidbody::resetAccumulators()
{
    forceAccumulator = glm::vec3{0.0f};
    angularAccumulator = glm::vec3{0.0f};
}

void ComponentRigidbody::integrateVelocity(glm::vec3 gravity, float deltaTime)
{
    glm::vec3 acceleration = forceAccumulator * inverseMass;
    if(useGravity)
    {
        acceleration += gravity;
    }

    velocity += acceleration * deltaTime;
    velocity *= std::exp(-damping * deltaTime);
    forceAccumulator = glm::vec3{0.0f};
}

void ComponentRigidbody::integrateAngularVelocity(float deltaTime)
{
    angularVelocity += angularAccumulator * deltaTime;
    angularVelocity *= std::exp(-angularDamping * deltaTime);
    angularAccumulator = glm::vec3{0.f};
}