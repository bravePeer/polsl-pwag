#pragma once
#include <glm/glm.hpp>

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