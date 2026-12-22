#pragma once
#include "component/entity.hpp"
#include "physics/physics_struct.hpp"
#include "physics/physics_collision.hpp"
#include "logger/logger_log_module.hpp"
#include "event/event_bus.hpp"
#include <vector>
#include <span>

inline constexpr LogModule logPhysicsEngine{"PhysicsEngine"};

constexpr float kGravityConst = 9.81f;
constexpr glm::vec3 kGravityVecConst = glm::vec3{0.f, -1.f, 0.f} * kGravityConst;

class PhysicsEngine
{
public:
    void addEntity(Entity& entity);

    void addEntities(std::span<std::unique_ptr<Entity>> entities);

    /// @brief Removes entity from physics. Call before destroying the entity.
    /// @warning Do not destroy entities inside onEvent of collision events,
    ///          pending events may still point to them.
    /// @param entity 
    void removeEntity(const Entity& entity);

    void step(float deltaTime);

private:
    EventBus& eventBus = EventBus::getEventBus();
    std::vector<PhysicsObject> entitiesCollider;
    std::vector<PhysicsObject> entitiesRigidbody;
    std::vector<CollidingObjects> lastCollidingObjects;
    std::vector<CollidingObjects> actualCollidingObjects;

    void solveRigidbody(float deltaTime);

    void solveCollisions();

    void resolveCollision(PhysicsObject& objA, PhysicsObject& objB, const CollideResult& collide) const;

    static bool pairLess(const CollidingObjects& a, const CollidingObjects& b);

    void notifyCollisions();
};