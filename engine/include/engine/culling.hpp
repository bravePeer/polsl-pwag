#pragma once
#include <vector>
#include "component/component_camera.hpp"
#include "component/component_mesh_renderer.hpp"
#include "component/component_transform.hpp"
#include "component/component_light.hpp"
#include "component/scene.hpp"
#include "component/entity.hpp"

class SceneCulling
{
public:

    void setCamera(ComponentCamera* newCamera)
    {
        if(!newCamera)
        {
            throw std::runtime_error("Camera can not be null!");
        }

        camera = newCamera;
    }
    
    std::vector<Entity*> getVisibleLights(Scene& scene)
    {
        const auto& sceneEntities = scene.getEntities();
        std::vector<Entity*> ret;

        for(const auto& entity : sceneEntities)
        {
            if(!entity->isActive())
            {
                continue;
            }

            /// Nothing to render
            if(!entity->getComponent<ComponentLight>())
            {
                continue;
            }

            /// Transform is needed for rendering
            if(!entity->getComponent<ComponentTransform>())
            {
                continue;
            }

            ret.push_back(entity.get());
            /// If is visible
            /// Checking sphere
        }

        return ret;
    }

    std::vector<Entity*> getVisibleEntities(Scene& scene)
    {
        const auto& sceneEntities = scene.getEntities();
        std::vector<Entity*> ret;

        for(const auto& entity : sceneEntities)
        {
            if(!entity->isActive())
            {
                continue;
            }

            /// Nothing to render
            if(!entity->getComponent<ComponentMeshRenderer>())
            {
                continue;
            }

            /// Transform is needed for rendering
            if(!entity->getComponent<ComponentTransform>())
            {
                continue;
            }

            /// If is visible
            if(isVisible(*entity))
            {
                ret.push_back(entity.get());
            }
        }

        return ret;
    }


private:
    ComponentCamera* camera = nullptr;

    bool isVisible(Entity& entity)
    {
        /// @todo
        return true;
    }
};