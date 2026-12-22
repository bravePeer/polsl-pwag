#include "physics/physics_engine.hpp"
#include <vector>
#include "physics/physics_collider.hpp"
#include "physics/physics_rigidbody.hpp"
#include "component/component_transform.hpp"
#include <stdexcept>
#include <format>
#include "physics/physics_collision_events.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <span>

void PhysicsEngine::addEntity(Entity& entity)
{
    auto collider = entity.getComponent<ComponentCollider>();
    auto rigidbody = entity.getComponent<ComponentRigidbody>();

    if(!(collider || rigidbody))
    {
        return;
    }

    auto transform = entity.getComponent<ComponentTransform>();
    if(!transform)
    {
        throw std::runtime_error("Entity must have transform component");
    }


    PhysicsObject object{
        .entity = &entity,
        .transform = transform,
        .collider = collider,
        .rigidbody = rigidbody
    };

    if(collider)
    {
        logPhysicsEngine.info(std::format("Added entity '{}' to collider vector", entity.getName()));
        entitiesCollider.push_back(object);
    }

    if(rigidbody)
    {
        logPhysicsEngine.info(std::format("Added entity '{}' to rigidbody vector", entity.getName()));
        entitiesRigidbody.push_back(object);
    }
}

void PhysicsEngine::addEntities(std::span<std::unique_ptr<Entity>> entities)
{
    for(const auto& entity : entities)
    {
        addEntity(*entity);
    }
}


void PhysicsEngine::removeEntity(const Entity& entity)
{
    auto isEntity = [&entity](const PhysicsObject& o) {
        return o.entity == &entity;
    };

    std::erase_if(entitiesCollider, isEntity);
    std::erase_if(entitiesRigidbody, isEntity);

    std::erase_if(lastCollidingObjects, [&entity](const CollidingObjects& c){
        return c.entityA == &entity || c.entityB == &entity;
    });
}

void PhysicsEngine::step(float deltaTime)
{
    // 1. Solve rigidbody
    solveRigidbody(deltaTime);
    // 2. Solve collisions
    solveCollisions();
    // 3. Notify collisions
    notifyCollisions();
}

void PhysicsEngine::solveRigidbody(float deltaTime)
{
    // Calculate and apply speed
    for(auto& entity : entitiesRigidbody)
    {
        auto* rigidbody = entity.rigidbody;
        if(rigidbody->isStatic())
        {
            entity.rigidbody->resetAccumulators();
            continue;
        }
        rigidbody->integrateVelocity(kGravityVecConst, deltaTime);
        glm::vec3 distance = rigidbody->getVelocity() * deltaTime;
        entity.transform->move(distance);

        rigidbody->integrateAngularVelocity(deltaTime);
        const glm::vec3 angularVelocity = rigidbody->getAngularVelocity();
        const float angularSpeed = glm::length(angularVelocity);
        if(angularSpeed > 0.0001f)
        {
            entity.transform->rotateLocal(angularSpeed * deltaTime, angularVelocity / angularSpeed);
        }
    }
}

void PhysicsEngine::solveCollisions()
{
    for(auto& objA : entitiesCollider)
    {
        for(auto& objB : entitiesCollider)
        {
            if(&objA == &objB)
            {
                break;
            }
            
            auto result = CollisionSolver::collide(objA, objB);
            if(result.hit)
            {
                resolveCollision(objA, objB, result);
                actualCollidingObjects.push_back(CollidingObjects{
                    .entityA = objA.entity,
                    .entityB = objB.entity,
                    .normal = result.normal
                });
            }
        }
    }
}

void PhysicsEngine::resolveCollision(PhysicsObject& objA, PhysicsObject& objB, const CollideResult& collide) const
{
    if(objA.collider->getIsTrigger() || objB.collider->getIsTrigger())
    {
        return;
    }

    float invMassA = objA.rigidbody ? objA.rigidbody->getInverseMass() : 0.f;
    float invMassB = objB.rigidbody ? objB.rigidbody->getInverseMass() : 0.f;
    float invMass = invMassA + invMassB;
    if(invMass == 0.f)
    {
        return;
    }

    glm::vec3 correction = collide.normal * (collide.penetration / invMass);
    objA.transform->move(-correction * invMassA);
    objB.transform->move(correction * invMassB);

    glm::vec3 velocityA = objA.rigidbody ? objA.rigidbody->getVelocity() : glm::vec3{0.f};
    glm::vec3 velocityB = objB.rigidbody ? objB.rigidbody->getVelocity() : glm::vec3{0.f};
    glm::vec3 relativeVelocity = velocityB - velocityA;
    float normalVelocity = glm::dot(relativeVelocity, collide.normal);
    if(normalVelocity < 0.f)
    {
        float restitution = std::max(objA.collider->getRestitution(), objB.collider->getRestitution());
        if(normalVelocity > -0.5f)
        {
            restitution = 0.f;
        }

        // Normal impulse (in Physics normalImpulse -> j)
        float normalImpulse = -(1.f + restitution) * normalVelocity / invMass;
        glm::vec3 impulse = normalImpulse * collide.normal;

        // Friction impulse (in Physics frictionImpulse -> jt)
        glm::vec3 tangentVelocity = relativeVelocity - normalVelocity * collide.normal;
        float tangentSpeed = glm::length(tangentVelocity);
        if(tangentSpeed > 0.0001f)
        {
            float friction = std::sqrt(objA.collider->getFriction() * objB.collider->getFriction());
            float frictionImpulse = std::min(tangentSpeed / invMass, friction * normalImpulse);
            impulse -= frictionImpulse * (tangentVelocity / tangentSpeed);
        }

        if(objA.rigidbody)
        {
            objA.rigidbody->applyImpulse(-impulse);
        }
        if(objB.rigidbody)
        {
            objB.rigidbody->applyImpulse(impulse);
        }
    }
}

bool PhysicsEngine::pairLess(const CollidingObjects& a, const CollidingObjects& b)
{
    std::less<Entity*> less;
    if(a.entityA != b.entityA)
    {
        return less(a.entityA, b.entityA);
    }
    return less(a.entityB, b.entityB);
}

void PhysicsEngine::notifyCollisions()
{
    std::vector<CollidingObjects> toExit;
    std::vector<CollidingObjects> toEnter;

    std::ranges::sort(actualCollidingObjects, pairLess);
    std::ranges::set_difference(actualCollidingObjects, lastCollidingObjects, std::back_inserter(toEnter), pairLess);
    std::ranges::set_difference(lastCollidingObjects, actualCollidingObjects, std::back_inserter(toExit), pairLess);
    std::swap(actualCollidingObjects, lastCollidingObjects);
    actualCollidingObjects.clear();

    for(auto& c : toEnter)
    {
        logPhysicsEngine.info(std::format("Enter collision '{}' '{}'", c.entityA->getName(), c.entityB->getName()));
        eventBus.publishEvent(EventCollisionEnter(c.entityA, c.entityB, c.normal));
    }

    for(auto& c : toExit)
    {
        logPhysicsEngine.info(std::format("Exit collision '{}' '{}'", c.entityA->getName(), c.entityB->getName()));
        eventBus.publishEvent(EventCollisionExit(c.entityA, c.entityB, c.normal));
    }
}