#pragma once
#include "event/event.hpp"
#include "component/entity.hpp"
#include <glm/glm.hpp>

template <typename D, EventType T>
class EventCollision : public EventBase<D, T>
{
public:
    EventCollision(Entity* entityA, Entity* entityB, glm::vec3 normal)
    : entityA(entityA), entityB(entityB), normal(normal)
    { }

    Entity* getEntityA() const
    {
        return entityA;
    }

    Entity* getEntityB() const
    {
        return entityB;
    }

    glm::vec3 getNormal() const
    {
        return normal;
    }

private:
    Entity* entityA;
    Entity* entityB;
    glm::vec3 normal;
};

class EventCollisionEnter : public EventCollision<EventCollisionEnter, EventType::CollisionEnter>
{
public:
    EventCollisionEnter(Entity* entityA, Entity* entityB, glm::vec3 normal)
    : EventCollision(entityA, entityB, normal)
    { }

};

class EventCollisionExit : public EventCollision<EventCollisionExit, EventType::CollisionExit>
{
public:
    EventCollisionExit(Entity* entityA, Entity* entityB, glm::vec3 normal)
    : EventCollision(entityA, entityB, normal)
    { }

};