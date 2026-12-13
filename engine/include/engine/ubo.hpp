#pragma once
#include <glm/glm.hpp>

struct UboFrame
{
    glm::mat4 view;
    glm::mat4 proj;
    glm::vec3 cameraPos;
};

struct UboModel
{
    glm::mat4 model;
    glm::mat4 normalMatrix;
};

struct UboLight {
    glm::vec3 position; 
    float type; // 0 = point, 1 = directional
    glm::vec3 color; 
    float intensity;
    glm::vec3 direction; 
    float range;
};

struct UboMaterial
{
    glm::vec4 colorDiffuse;
    glm::vec3 colorSpecular;
    float colorShiness;
    glm::vec3 colorAmbient;
    float padding;
};