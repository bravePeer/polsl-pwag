#pragma once
#include "physics/physics_collision_shapes.hpp"
#include "physics/physics_struct.hpp"

struct CollideResult
{
    bool hit = false;
    glm::vec3 normal{0.f}; // A -> B
    float penetration = 0.f;
};

class CollisionSolver
{
public:
    static CollideResult collide(const PhysicsObject& objA, const PhysicsObject& objB);

private:
    static CollideResult collide(const PhysicsObject& objA, const CollisionShapePlane& shapeA, const PhysicsObject& objB, const CollisionShapeSphere& shapeB);

    static CollideResult collide(const PhysicsObject& objA, const CollisionShapeSphere& shapeA, const PhysicsObject& objB, const CollisionShapePlane& shapeB);
    
    static CollideResult collide(const PhysicsObject& objA, const CollisionShapeSphere& shapeA, const PhysicsObject& objB, const CollisionShapeSphere& shapeB);

    static CollideResult collide(const PhysicsObject& objA, const CollisionShapePlane& shapeA, const PhysicsObject& objB, const CollisionShapePlane& shapeB);
};