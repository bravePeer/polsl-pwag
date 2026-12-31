#include "app/app.hpp"
#include "engine/engine.hpp"
#include "resource/resource_models.hpp"
#include "component/component_movement.hpp"
#include "component/component_any.hpp"
#include "component/component_mesh_renderer.hpp"
#include "component/component_light.hpp"
#include "resource/resource_material.hpp"
#include "resource/parser/parser_obj.hpp"
#include "physics/physics_engine.hpp"
#include "physics/physics_rigidbody.hpp"
#include "app/app_config.hpp"
#include "app/game/component_player.hpp"
#include "app/scenes/scene_game_airport.hpp"

void App::init()
{
    sceneLoadGameAirport(resourceManager, scene);

    physics.addEntities(scene.getEntities());

    auto ref = resourceManager.getResourcesByType<ResourceMesh>();
    vkEngine.loadMeshes(ref);
    auto textures = resourceManager.getResourcesByType<ResourceTexture>();
    vkEngine.loadTextures(textures);
    auto materialsRef = resourceManager.getResourcesByType<ResourceMaterial>();
    vkEngine.loadMaterials(materialsRef);
    
    vkEngine.initBuffers(scene.getEntities());

    scene.initialize();

    vkEngine.updateSun(
        glm::vec3{5.f, 5.f, -15.f},
        glm::vec3{.9f, .9f, .9f},
        glm::vec3{0.f, -1.f, 0.f},
        0.7f,
        0.1f
    );
}