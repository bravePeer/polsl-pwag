#pragma once
#include "component/component.hpp"
#include "resource/resource_mesh.hpp"
#include "resource/resource_texture.hpp"

class ComponentMeshRenderer : public Component
{
public:
    explicit ComponentMeshRenderer(ResourceMesh* newMesh, ResourceTexture* newTexture)
    : mesh(newMesh), texture(newTexture)
    { }

    void setMesh(ResourceMesh* newMesh, ResourceTexture* newTexture)
    {
        mesh = newMesh;
        texture = newTexture;
    }

    const ResourceMesh* getMesh() const
    {
        return mesh;
    }

    const ResourceTexture* getTexture() const
    {
        return texture;
    }

    std::pair<const ResourceMesh*, const ResourceTexture*> getMeshTexture() const
    {
        return std::pair<const ResourceMesh*, const ResourceTexture*>(mesh, texture);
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
        return texture->getIndex();
    }

private:
    ResourceMesh* mesh = nullptr;
    ResourceTexture* texture = nullptr;
    uint32_t uboOffset = 0;
};