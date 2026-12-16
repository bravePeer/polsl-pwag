#pragma once
#include <glm/glm.hpp>

struct UboFrame
{
    glm::mat4 view;
    glm::mat4 proj;
    glm::vec3 cameraPos;

    uint32_t lightCount;

    /* Directional light */
    glm::vec3 sunPosition;
    float sunIntensity;
    glm::vec3 sunColor;
    float ambientStrength;
    glm::vec3 sunDirection;
};

struct UboMaterial
{
    glm::vec4 colorDiffuse;
    glm::vec3 colorSpecular;
    float colorShiness;
    glm::vec3 colorAmbient;
    float padding;
};

enum class UboLightType : uint32_t
{
    Directional,
    Point,
    Spotlight
};

struct UboLight {
    glm::vec3 position; 
    UboLightType type;
    glm::vec3 color;
    float intensity;
    glm::vec3 direction;
    float range;
};

struct UboModel
{
    glm::mat4 model;
    glm::mat4 normalMatrix;
};