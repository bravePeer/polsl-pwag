#pragma once
#include <glm/glm.hpp>

struct UboCamera
{
    glm::mat4 view;
    glm::mat4 projection;
    // glm::vec3 position;
};

struct UniformBufferObject
{
    glm::mat4 model;
    glm::mat4 view;
    glm::mat4 proj;
};

struct UboMaterial
{
    glm::vec4 colorDiffuse;
    glm::vec3 colorSpecular;
    float colorShiness;
    glm::vec3 colorAmbient;
    float padding;
};