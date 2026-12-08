#pragma once
#include "component/component.hpp"
#include "event/event_listener.hpp"
#include "event/event_dispatcher.hpp"
#include "physics/physics_rigidbody.hpp"
#include "component/component_transform.hpp"
#include <glm/glm.hpp>
#include "logger/logger_log_module.hpp"
#include "event/events/events_keyboard.hpp"
#include "event/event_bus.hpp"
#include "component/entity.hpp"
#include <stdexcept>
#include <algorithm>
#include "physics/physics_collision_events.hpp"

inline constexpr LogModule logComponentPlayer{"ComponentPlayer"};

class ComponentPlayer : public Component, public EventListener
{
public:
    explicit ComponentPlayer(Entity* terrain)
    : terrain(terrain)
    { }

    ~ComponentPlayer() override
    {
        eventBus.removeListener(this);
    }

    void onInitialize() override
    {
        eventBus.addListener(this);
        rigidbody = getOwner()->getComponent<ComponentRigidbody>();
        transform = getOwner()->getComponent<ComponentTransform>();
        if(!rigidbody)
        {
            throw std::runtime_error("Player must have ComponentRigidbody");
        }
        if(!transform)
        {
            throw std::runtime_error("Player must have ComponentTransform");
        }
    }

    void fixedUpdate(float deltaTime) override
    {
        glm::vec3 control{0.f};
        if(!isGrounded)
        {
            if(rollRight)
            {
                control.z -= rollPower;
            }
            if(rollLeft)
            {
                control.z += rollPower;
            }
        }

        if(pitchUp)
        {
            control.x += pitchPower;
        }
        if(pitchDown)
        {
            control.x -= pitchPower;
        }
        if(yawRight)
        {
            control.y -= yawPower;
        }
        if(yawLeft)
        {
            control.y += yawPower;
        }
            
        const glm::vec3 localVelocity = glm::inverse(transform->getRotation()) * rigidbody->getVelocity();
        const float forwardSpeed = std::max(-localVelocity.z, 0.f);
        
        const float controlEffectiveness = std::min(forwardSpeed / fullControlSpeed, 1.f);
        control *= controlEffectiveness;

        control.y -= localVelocity.x * yawStability;
        rigidbody->addAngularAcceleration(control);

        const float lift = forwardSpeed * (liftBase * forwardSpeed - liftSlope * localVelocity.y);
        const float side = -sideDrag * forwardSpeed * localVelocity.x;
        const float drag = dragCoefficient * forwardSpeed * forwardSpeed;

        rigidbody->addForce(transform->getUp() * lift);
        rigidbody->addForce(transform->getRight() * side);
        rigidbody->addForce(-transform->getForward() * drag);

        if(throttle)
        {
            rigidbody->addForce(transform->getForward() * thrust);
        }
    } 

    void onEvent(const Event& event) override
    {
        EventDispatcher dispatcher(event);
        
        dispatcher.dispatch<EventKeyPress>([this](const EventKeyPress& event){
            switch(event.getKeyValue())
            {
            using enum InputButtonId;
            case Up:
                pitchDown = true;
                break;
            case Down:
                pitchUp = true;
                break;
            case Left:
                rollLeft = true;
                break;
            case Right:
                rollRight = true;
                break;
            case Q:
                yawLeft = true;
                break;
            case E:
                yawRight = true;
                break;
            case Space:
                throttle = true;
                break;
            default:
                break;
            }
        });

        dispatcher.dispatch<EventKeyRelease>([this](const EventKeyRelease& event){
            switch(event.getKeyValue())
            {
            using enum InputButtonId;
            case Up:
                pitchDown = false;
                break;
            case Down:
                pitchUp = false;
                break;
            case Left:
                rollLeft = false;
                break;
            case Right:
                rollRight = false;
                break;
            case Q:
                yawLeft = false;
                break;
            case E:
                yawRight = false;
                break;
            case Space:
                throttle = false;
                break;
            default:
                break;
            }
        });
    
        dispatcher.dispatch<EventCollisionEnter>([this](const EventCollisionEnter& e){
            if(((e.getEntityA() == this->terrain) && (e.getEntityB() == this->getOwner())) 
                || ((e.getEntityA() == this->getOwner()) && (e.getEntityB() == this->terrain)))
            {
                isGrounded = true;
            }
        });

        dispatcher.dispatch<EventCollisionExit>([this](const EventCollisionExit& e){
            if(((e.getEntityA() == this->terrain) && (e.getEntityB() == this->getOwner())) 
                || ((e.getEntityA() == this->getOwner()) && (e.getEntityB() == this->terrain)))
            {
                isGrounded = false;
            }
        });
    }

private:
    EventBus& eventBus = EventBus::getEventBus();
    ComponentRigidbody* rigidbody = nullptr;
    ComponentTransform* transform = nullptr;
    Entity* terrain;

    bool pitchUp = false;
    bool pitchDown = false;
    bool rollLeft = false;
    bool rollRight = false;
    bool yawLeft = false;
    bool yawRight = false;
    bool throttle = false;
    bool isGrounded = true;

    float pitchPower = 2.f;
    float rollPower = 4.f;
    float yawPower = 1.f;
    
    float thrust = 1000.f;
    float liftBase = 6.f;
    float liftSlope = 50.f;
    float sideDrag = 20.f;
    float dragCoefficient = 2.f;
    float yawStability = 0.1f;
    float fullControlSpeed = 15.f;
};