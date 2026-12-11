#pragma once
#include "resource/resource.hpp"
#include <glm/glm.hpp>
#include "resource/resource_texture.hpp"

constexpr uint32_t kDefaultMaterialIndex = static_cast<uint32_t>(-1);

/// @brief Texture + color
class ResourceMaterial : public Resource
{
public:
    struct ResourceMaterialData
    {
        /// @brief Color base/diffuse, Kd with alpha
        glm::vec4 colorDiffuse{1.0f};
        /// @brief Ks
        glm::vec3 colorSpecular{1.0f};
        /// @brief Ns
        float colorShiness = 1.0f;
        /// @brief Ka
        glm::vec3 colorAmbient{1.0f};
    };

    explicit ResourceMaterial(const std::string& nameId, const ResourceMaterial::ResourceMaterialData& materialData, ResourceTexture* texture = nullptr)
    : Resource(nameId), materialData(materialData), texture(texture)
    { }


    static std::string_view getClassName()
    {
        return "ResourceMaterial";
    }

    void setTexture(ResourceTexture* newTexture)
    {
        texture = newTexture;
    }

    uint32_t getTextureIndex() const
    {
        return texture ? texture->getIndex() : 0;
    }

    void setIndex(uint32_t newIndex)
    {
        index = newIndex;
    }

    uint32_t getIndex() const
    {
        return index;
    }

    void setColorDiffuse(glm::vec4 newColorDiffuse)
    {
        materialData.colorDiffuse = newColorDiffuse;
    }

    glm::vec4 getColorDiffuse() const
    {
        return materialData.colorDiffuse;
    }

    void setColorSpecular(glm::vec3 newColorSpecular)
    {
        materialData.colorSpecular = newColorSpecular;
    }

    glm::vec3 getColorSpecular() const
    {
        return materialData.colorSpecular;
    }

    void setColorShiness(float newColorShiness)
    {
        materialData.colorShiness = newColorShiness;
    }

    float getColorShiness() const
    {
        return materialData.colorShiness;
    }

    void setColorAmbient(glm::vec3 newColorAmbient)
    {
        materialData.colorAmbient = newColorAmbient;
    }

    glm::vec3 getColorAmbient() const
    {
        return materialData.colorAmbient;
    }

private:
    uint32_t index = kDefaultMaterialIndex;
    ResourceMaterialData materialData;
    ResourceTexture* texture = nullptr;

    bool doLoad() override
    {
        return true;
    }

    void doUnload() override
    {
        
    }
};