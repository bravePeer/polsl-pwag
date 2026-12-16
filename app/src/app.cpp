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

void loadScene(ResourceManager& resourceManager, Scene& scene, PhysicsEngine& physics)
{
    auto planeMesh = resourceManager.load<ResourceMesh>("plane",
        std::make_unique<ResourceMesh::ResourceMeshData>(
            createCube(1000.f,1000.f,.001f)
    )).get();
    auto cubeMesh = resourceManager.load<ResourceMesh>("cube", 
        std::make_unique<ResourceMesh::ResourceMeshData>(
            createCube(.5f,.5f,.5f)
    )).get();
    auto coneMesh = resourceManager.load<ResourceMesh>("cone", 
        std::make_unique<ResourceMesh::ResourceMeshData>(
            createCone(.3f, .4f)
    )).get();
    auto sphereMeshR1 = resourceManager.load<ResourceMesh>("sphere", 
        std::make_unique<ResourceMesh::ResourceMeshData>(
            createSphere(1.f)
    )).get();

    auto textureDefault = resourceManager.load<ResourceTexture>("default", ResourceTexture::ResourceTexturePixel{255, 255, 255});

    auto [objSimpleAirplaneMesh, objSimpleAirplaneMeshMaterial] = loadObjWithMaterials("../assets/models/simple_plane/out/simple_plane.obj", resourceManager, "obj_simple_plane");
    for(auto& mat : objSimpleAirplaneMeshMaterial)
    {
        mat->setTexture(textureDefault.get());
    }
    
    auto textureTexture = resourceManager.load<ResourceTexture>("texture", "../assets/textures/texture_raw.ppm");
    
    auto material = resourceManager.load<ResourceMaterial>("testMaterial", 
        ResourceMaterial::ResourceMaterialData{
            .colorDiffuse = glm::vec4{0.f, 1.f, 0.f, 1.f},
            .colorSpecular = glm::vec3{.8f, .8f, .8f},
            .colorShiness = 1.f,
            .colorAmbient = glm::vec3{0.f, 1.f, 0.f}
        }, 
        textureDefault.get()
    );

    auto& camera = scene.createEntity("main_camera");
    camera.addComponent<ComponentCamera>()->setAspectRatio(static_cast<float>(kWidth) / static_cast<float>(kHeight));
    auto* cameraTransformComponent = camera.addComponent<ComponentTransform>();
    camera.addComponent<CompoenentMovement>();

    auto& terrain = scene.createEntity("terrain");
    terrain.addComponent<ComponentMeshRenderer>(planeMesh, std::vector<ResourceMaterial*>{material.get()});
    terrain.addComponent<ComponentTransform>()->setPosition({0.f, -2.f, 0.f});
    terrain.addComponent<ComponentCollider>(CollisionShapePlane{.normal = glm::vec3{0.f, 1.f, 0.f}});
    physics.addEntity(terrain);
    
    auto& sphere = scene.createEntity("sphere");
    sphere.addComponent<ComponentMeshRenderer>(sphereMeshR1, std::vector<ResourceMaterial*>{material.get()});
    sphere.addComponent<ComponentTransform>()->setPosition({5.f, 10.5f, -5.5f});
    sphere.addComponent<ComponentRigidbody>(1 / 100.f, true);
    sphere.addComponent<ComponentCollider>(CollisionShapeSphere{.radius = 1.f});
    physics.addEntity(sphere);

    auto& sphere2 = scene.createEntity("sphere2");
    sphere2.addComponent<ComponentMeshRenderer>(sphereMeshR1, std::vector<ResourceMaterial*>{material.get()});
    sphere2.addComponent<ComponentTransform>()->setPosition({4.f, 15.5f, -5.f});
    sphere2.addComponent<ComponentRigidbody>(1 / 100.f, true);
    sphere2.addComponent<ComponentCollider>(CollisionShapeSphere{.radius = 1.f});
    physics.addEntity(sphere2);

    auto& planeEntity = scene.createEntity("airplane");
    planeEntity.addComponent<ComponentMeshRenderer>(objSimpleAirplaneMesh, objSimpleAirplaneMeshMaterial);
    auto* planeTransformComponent = planeEntity.addComponent<ComponentTransform>();
    planeTransformComponent->setPosition({0.f, 0.f, -5.5f});
    cameraTransformComponent->setParent(planeTransformComponent);
    cameraTransformComponent->setPosition({0.f, 2.f, 8.f});
    planeEntity.addComponent<ComponentRigidbody>(1 / 100.f, true);
    planeEntity.addComponent<ComponentCollider>(CollisionShapeSphere{.radius = 1.f});
    planeEntity.addComponent<ComponentPlayer>(&terrain);
    physics.addEntity(planeEntity);

    auto& mesh2 = scene.createEntity();
    mesh2.addComponent<ComponentMeshRenderer>(cubeMesh, std::vector<ResourceMaterial*>{material.get()});
    mesh2.addComponent<ComponentTransform>()->setPosition({0.f, 0.f, -10.5f});
    mesh2.addComponent<ComponentAny>([](ComponentAny* comp, float deltaTime){
        auto transform = comp->getOwner()->getComponent<ComponentTransform>();
        const float angle = 3.141f * deltaTime / 2;
        transform->rotate(angle, glm::vec3(0.f, 1.f, 0.f));
    });

    auto& mesh3 = scene.createEntity();
    mesh3.addComponent<ComponentMeshRenderer>(coneMesh, std::vector<ResourceMaterial*>{material.get()});
    mesh3.addComponent<ComponentTransform>()->setPosition({-.4f, 0.f, -10.5f});
    mesh3.addComponent<ComponentAny>([](ComponentAny* comp, float deltaTime){
        auto transform = comp->getOwner()->getComponent<ComponentTransform>();
        const float angle = 3.141f * deltaTime / 2;
        transform->rotate(angle, glm::vec3(1.f, 1.f, 1.f));
    });

    {
        auto& light = scene.createEntity();
        light.addComponent<ComponentLight>(
            LightType::Point,
            glm::vec3{1.f, 1.f, 1.f},
            glm::vec3{0.f, -1.f, 0.f},
            5.f,
            20.f
        );
        light.addComponent<ComponentTransform>()->setPosition({3.f, 1.f, -5.5f});
    }
    {
        auto& light = scene.createEntity();
        light.addComponent<ComponentLight>(
            LightType::Spotlight,
            glm::vec3{1.f, 1.f, 0.6f},
            glm::vec3{0.f, -1.f, 0.f},
            10.f,
            20.f
        );
        light.addComponent<ComponentTransform>()->setPosition({0.f, 4.f, -10.5f});
    }
}

void App::init()
{
    loadScene(resourceManager, scene, physics);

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