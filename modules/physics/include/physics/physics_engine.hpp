#pragma once
#include <vector>
#include "component/entity.hpp"
#include "physics/physics_collider.hpp"
#include "physics/physics_rigidbody.hpp"
#include "component/component_transform.hpp"
#include <stdexcept>
#include "physics/physics_struct.hpp"
#include "physics/physics_collision.hpp"
#include "logger/logger_log_module.hpp"
#include <format>
#include <glm/gtx/string_cast.hpp>
#include <ranges>
#include "event/event_bus.hpp"
#include "physics/physics_collision_events.hpp"
#include <algorithm>
#include <cmath>

inline constexpr LogModule logPhysicsEngine{"PhysicsEngine"};

constexpr float kGravityConst = 9.81f;
constexpr glm::vec3 kGravityVecConst = glm::vec3{0.f, -1.f, 0.f} * kGravityConst;

class PhysicsEngine
{
public:
    void addEntity(Entity& entity)
    {
        auto transform = entity.getComponent<ComponentTransform>();
        if(!transform)
        {
            throw std::runtime_error("Entity must have transform component");
        }

        auto collider = entity.getComponent<ComponentCollider>();
        auto rigidbody = entity.getComponent<ComponentRigidbody>();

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

    void removeEntity(Entity& entity)
    {
        auto collider = entity.getComponent<ComponentCollider>();
        auto rigidbody = entity.getComponent<ComponentRigidbody>();
        
        for(auto it = entitiesCollider.begin(); it != entitiesCollider.end(); it++)
        {
            if(it->collider == collider)
            {
                entitiesCollider.erase(it);
                break;
            }
        }

        for(auto it = entitiesRigidbody.begin(); it != entitiesRigidbody.end(); it++)
        {
            if(it->rigidbody == rigidbody)
            {
                entitiesRigidbody.erase(it);
                break;
            }
        }

        std::erase_if(lastCollidingObjects, [&entity](const CollidingObjects& c){
            return c.entityA == &entity || c.entityB == &entity;
        });
    }

    void step(float deltaTime)
    {
        // 1. Solve rigidbody
        solveRigidbody(deltaTime);
        // 2. Solve collisions
        solveCollisions();
        // 3. Notify collisions
        notifyCollisions();
    }

private:
    EventBus& eventBus = EventBus::getEventBus();
    std::vector<PhysicsObject> entitiesCollider;
    std::vector<PhysicsObject> entitiesRigidbody;
    std::vector<CollidingObjects> lastCollidingObjects;
    std::vector<CollidingObjects> actualCollidingObjects;

    void solveRigidbody(float deltaTime)
    {
        // Calculate and apply speed
        for(auto& entity : entitiesRigidbody)
        {
            auto* rigidbody = entity.rigidbody;
            if(rigidbody->isStatic())
            {
                entity.rigidbody->resetForce();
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

    void solveCollisions()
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

    void resolveCollision(PhysicsObject& objA, PhysicsObject& objB, const CollideResult& collide) const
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

    static bool pairLess(const CollidingObjects& a, const CollidingObjects& b)
    {
        std::less<Entity*> less;
        if(a.entityA != b.entityA)
        {
            return less(a.entityA, b.entityA);
        }
        return less(a.entityB, b.entityB);
    }

    void notifyCollisions()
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
};