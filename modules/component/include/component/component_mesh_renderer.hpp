#pragma once
#include "component/component.hpp"
#include "resource/resource_mesh.hpp"
#include "resource/resource_material.hpp"
#include <vector>
#include <span>

class ComponentMeshRenderer : public Component
{
public:
    explicit ComponentMeshRenderer(ResourceMesh* newMesh, const std::vector<ResourceMaterial*>& newMaterial)
    : mesh(newMesh), materials(newMaterial)
    { }

    void setMesh(ResourceMesh* newMesh)
    {
        mesh = newMesh;
    }

    const ResourceMesh* getMesh() const
    {
        return mesh;
    }

    const ResourceMaterial* getMaterial(uint32_t slot) const
    {
        return slot < materials.size() ? materials[slot] : materials.front();
    }

    std::span<ResourceMaterial* const> getMaterials() const
    {
        return materials;
    }

    uint32_t getTextureIndex(uint32_t slot) const
    {
        return slot < materials.size() ? materials[slot]->getTextureIndex() : materials.front()->getTextureIndex();
    }

private:
    ResourceMesh* mesh = nullptr;
    std::vector<ResourceMaterial*> materials{};
};