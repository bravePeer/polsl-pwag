#pragma once
#include "resource/resource.hpp"
#include <glm/glm.hpp>
#include "resource/resource_texture.hpp"

/// @brief Texture + color
class ResourceMaterial : public Resource
{
public:
    explicit ResourceMaterial(const std::string& nameId, glm::vec4 colorDiffuse, ResourceTexture* texture)
    : Resource(nameId), colorDiffuse(colorDiffuse), texture(texture)
    { }

    uint32_t getTextureIndex() const
    {
        return texture->getIndex();
    }

    void setIndex(uint32_t newIndex)
    {
        index = newIndex;
    }

    uint32_t getIndex() const
    {
        return index;
    }

private:
    uint32_t index = 0;
    /// @brief Color base/diffuse, Kd with alpha
    glm::vec4 colorDiffuse{1.0f};
    /// @brief Ks
    glm::vec3 colorSpecular{1.0f};
    /// @brief Ns
    float colorShiness = 1.0f;
    /// @brief Ka
    glm::vec3 colorAmbient{1.0f};
    ResourceTexture* texture = nullptr;


    bool doLoad() override
    {
        return true;
    }

    void doUnload() override
    {
        
    }
};