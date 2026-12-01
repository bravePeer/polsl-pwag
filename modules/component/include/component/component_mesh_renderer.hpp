#pragma once
#include "component/component.hpp"
#include "resource/resource_mesh.hpp"
// #include "resource/resource_texture.hpp"
#include "resource/resource_material.hpp"

class ComponentMeshRenderer : public Component
{
public:
    explicit ComponentMeshRenderer(ResourceMesh* newMesh, ResourceMaterial* newMaterial)
    : mesh(newMesh), material(newMaterial)
    { }

    void setMesh(ResourceMesh* newMesh, ResourceMaterial* newMaterial)
    {
        mesh = newMesh;
        material = newMaterial;
    }

    const ResourceMesh* getMesh() const
    {
        return mesh;
    }

    const ResourceMaterial* getMaterial() const
    {
        return material;
    }

    std::pair<const ResourceMesh*, const ResourceMaterial*> getMeshMaterial() const
    {
        return std::pair<const ResourceMesh*, const ResourceMaterial*>(mesh, material);
    }

    uint32_t getUboOffests() const
    {
        return uboOffset;
    }
    
    void setOffests(uint32_t uboOffsett)
    {
        uboOffset = uboOffsett;
    }

    uint32_t getTextureIndex() const
    {
        return material->getTextureIndex();
    }

private:
    ResourceMesh* mesh = nullptr;
    ResourceMaterial* material = nullptr;
    uint32_t uboOffset = 0;
};