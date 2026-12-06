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
    }

    void step(float deltaTime)
    {
        // 1. Solve rigidbody
        solveRigidbody(deltaTime);
        // 2. Solve collisions
        solveCollisions(deltaTime);
        // 3. Resolve
    }

private:
    std::vector<PhysicsObject> entitiesCollider;
    std::vector<PhysicsObject> entitiesRigidbody;

    void solveRigidbody(float deltaTime)
    {
        // Calculate and apply speed
        for(auto& entity : entitiesRigidbody)
        {
            auto* rigidbody = entity.rigidbody;
            if(rigidbody->getInverseMass() == 0)
            {
                continue;
            }

            glm::vec3 acceleration = rigidbody->getAcceleration();
            if(rigidbody->isUseGravity())
            {
                acceleration += kGravityVecConst;
            } 

            rigidbody->addVelocity(acceleration * deltaTime);
            glm::vec3 distance = rigidbody->getVelocity() * deltaTime;
            
            logPhysicsEngine.verbose(std::format("invMass: {}, force: {}, acceleration: {}, velocity {}, distance: {}, ",
                rigidbody->getInverseMass(),
                glm::to_string(rigidbody->getForce()),
                glm::to_string(acceleration),
                glm::to_string(rigidbody->getVelocity()),
                glm::to_string(distance))
            );
            entity.transform->move(distance);
            entity.rigidbody->resetForce();
        }
    }

    void solveCollisions(float deltaTime)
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
                    resolve(objA, objB, result);
                    // objA.transform->move(result.normal * result.penetration);
                }

            }
        }
    }

    void resolve(PhysicsObject& objA, PhysicsObject& objB, const CollideResult& collide)
    {
        float invMassA = objA.rigidbody ? objA.rigidbody->getInverseMass() : 0.f;
        float invMassB = objB.rigidbody ? objB.rigidbody->getInverseMass() : 0.f;
        float invMass = invMassA + invMassB;
        if(invMass == 0.f)
        {
            return;
            // continue;
        }

        glm::vec3 correction = collide.normal * (collide.penetration / invMass);
        objA.transform->move(-correction * invMassA);
        objB.transform->move(correction * invMassB);

        glm::vec3 velocityA = objA.rigidbody ? objA.rigidbody->getVelocity() : glm::vec3{0.f};
        glm::vec3 velocityB = objB.rigidbody ? objB.rigidbody->getVelocity() : glm::vec3{0.f};
        float velocityRel = glm::dot(velocityB - velocityA, collide.normal);
        if(velocityRel < 0.f)
        {
            float restitution = std::max(objA.collider->getRestitution(), objB.collider->getRestitution());
            if(velocityRel > -0.5f)
            {
                restitution = 0.f;
            }

            float j = -(1.f + restitution) * velocityRel / invMass;
            if(objA.rigidbody)
            {
                objA.rigidbody->setVelocity(velocityA - j * invMassA * collide.normal);
            }
            if(objB.rigidbody)
            {
                objB.rigidbody->setVelocity(velocityB + j * invMassB * collide.normal);
            }
        }
    }
};