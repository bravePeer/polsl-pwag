#pragma once
#include "resource/resource.hpp"
#include <glm/glm.hpp>
#include "resource/resource_texture.hpp"

/// @brief Texture + color
class ResourceMaterial : public Resource
{
public:

private:
    glm::vec4 baseColor{1.0f};
    ResourceTexture* texture = nullptr;
};