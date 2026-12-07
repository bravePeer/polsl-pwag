#pragma once
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtx/norm.hpp>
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
    static CollideResult collide(PhysicsObject& objA, PhysicsObject& objB)
    {
        return std::visit([&](const auto& shapeA, const auto& shapeB){
            return collide(objA, shapeA, objB, shapeB);
        }, objA.collider->getShape(), objB.collider->getShape());
    }

private:
    static CollideResult collide(PhysicsObject& objA, const CollisionShapePlane& shapeA, PhysicsObject& objB, const CollisionShapeSphere& shapeB)
    {
        glm::vec3 relative = objB.transform->getPosition() - objA.transform->getPosition();
        float distance = glm::dot(shapeA.normal, relative) - shapeA.distance;
        if(distance < shapeB.radius)
        {
            return CollideResult{
                .hit = true,
                .normal = shapeA.normal,
                .penetration = shapeB.radius - distance
            };    
        }
        
        return CollideResult{
            .hit = false
        };
    }

    static CollideResult collide(PhysicsObject& objA, const CollisionShapeSphere& shapeA, PhysicsObject& objB, const CollisionShapePlane& shapeB)
    {
        auto ret = collide(objB, objA);
        ret.normal = -ret.normal;
        return ret;
    }
    
    static CollideResult collide(PhysicsObject& objA, const CollisionShapeSphere& shapeA, PhysicsObject& objB, const CollisionShapeSphere& shapeB)
    {
        float distance2 = glm::distance2(objA.transform->getPosition(), objB.transform->getPosition());

        if(distance2 <= (shapeA.radius + shapeB.radius) * (shapeA.radius + shapeB.radius))
        {
            if(distance2 <= 0.0001f)
            {
                return CollideResult{
                    .hit = true,
                    .normal = glm::vec3{0.f, 1.f, 0.f},
                    .penetration = shapeA.radius + shapeB.radius - std::sqrt(distance2)
                };
            }

            return CollideResult{
                .hit = true,
                .normal = glm::normalize(objB.transform->getPosition() - objA.transform->getPosition()),
                .penetration = shapeA.radius + shapeB.radius - std::sqrt(distance2)
            };
        }

        return CollideResult{
            .hit = false
        };
    }

    static CollideResult collide(PhysicsObject& objA, const CollisionShapePlane& shapeA, PhysicsObject& objB, const CollisionShapePlane& shapeB)
    {
        return CollideResult{
            .hit = false
        };
    }
};