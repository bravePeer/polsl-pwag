#pragma once
#include "component/component.hpp"
#include <vector>
#include "component/entity.hpp"
#include "component/component_light.hpp"

class ComponentAirportLights : public Component
{
public:
    explicit ComponentAirportLights(std::vector<Entity*> runwayLights)
    : runwayLights(runwayLights)
    { }

    void update(float deltaTime) override
    {
        timeAccumulator += deltaTime;
        if(timeAccumulator < durationTime)
        {
            return;
        }

        {
            auto* light0 = runwayLights[2 * lightIndex]->getComponent<ComponentLight>();
            light0->setIntensity(0.f);
            auto* light1 = runwayLights[2 * lightIndex + 1]->getComponent<ComponentLight>();
            light1->setIntensity(0.f);
        }

        timeAccumulator = 0.f;
        lightIndex = (lightIndex >= (runwayLights.size() / 2) - 1) ? 0 : lightIndex + 1;

        {
            auto* light0 = runwayLights[2 * lightIndex]->getComponent<ComponentLight>();
            light0->setIntensity(maxIntensity);
            auto* light1 = runwayLights[2 * lightIndex + 1]->getComponent<ComponentLight>();
            light1->setIntensity(maxIntensity);
        }
    }

private:
    std::vector<Entity*> runwayLights;

    const float durationTime = .2f;
    const int32_t lightUpCount = 3;

    float timeAccumulator = 0.f;
    size_t lightIndex = 0;
    float maxIntensity = 20.f;
};
