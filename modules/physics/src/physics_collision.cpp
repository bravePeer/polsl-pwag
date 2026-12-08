#include "physics/physics_collision.hpp"
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtx/norm.hpp>
 
CollideResult CollisionSolver::collide(const PhysicsObject& objA, const PhysicsObject& objB)
{
    return std::visit([&](const auto& shapeA, const auto& shapeB){
        return collide(objA, shapeA, objB, shapeB);
    }, objA.collider->getShape(), objB.collider->getShape());
}

CollideResult CollisionSolver::collide(const PhysicsObject& objA, const CollisionShapePlane& shapeA, const PhysicsObject& objB, const CollisionShapeSphere& shapeB)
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

CollideResult CollisionSolver::collide(const PhysicsObject& objA, const CollisionShapeSphere& shapeA, const PhysicsObject& objB, const CollisionShapePlane& shapeB)
{
    auto ret = collide(objB, shapeB, objA, shapeA);
    ret.normal = -ret.normal;
    return ret;
}

CollideResult CollisionSolver::collide(const PhysicsObject& objA, const CollisionShapeSphere& shapeA, const PhysicsObject& objB, const CollisionShapeSphere& shapeB)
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

CollideResult CollisionSolver::collide(const PhysicsObject&, const CollisionShapePlane&, const PhysicsObject&, const CollisionShapePlane&)
{
    return CollideResult{
        .hit = false
    };
}