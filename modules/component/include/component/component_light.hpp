#pragma once
#include <glm/glm.hpp>
#include "component/component.hpp"

enum class LightType : uint32_t
{
    Directional,
    Point,
    Spotlight
};

class ComponentLight : public Component
{
public:
    explicit ComponentLight(LightType lightType, glm::vec3 color, glm::vec3 direction, float intensity, float range)
    : lightType(lightType), color(color), direction(direction), range(range), intensity(intensity)
    { }

    LightType getLightType() const
    {
        return lightType;
    }

    glm::vec3 getColor() const
    {
        return color;
    }
    
    glm::vec3 getDirection() const
    {
        return direction;
    }

    float getRange() const
    {
        return range;
    }

    float getIntensity() const
    {
        return intensity;
    }

    void setIntensity(float newIntensity)
    {
        intensity = newIntensity;
    }

private:
    LightType lightType;
    glm::vec3 color;
    glm::vec3 direction;
    float range;
    float intensity;
};