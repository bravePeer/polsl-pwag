#include "app/app.hpp"
#include "engine/engine.hpp"
#include "resource/resource_models.hpp"
#include "component/component_movement.hpp"
#include "component/component_any.hpp"
#include "component/component_mesh_renderer.hpp"
#include "resource/resource_material.hpp"
#include "resource/parser/parser_obj.hpp"

void loadScene(VulkanEngine& vkEngine, ResourceManager& resourceManager, Scene& scene)
{
    resourceManager.load<ResourceMesh>("cube", 
        std::make_unique<ResourceMesh::ResourceMeshData>(
            createCube(.5f,.5f,.5f)
    ));
    auto cubeMesh = resourceManager.getResource<ResourceMesh>("cube");
    resourceManager.load<ResourceMesh>("cone", 
        std::make_unique<ResourceMesh::ResourceMeshData>(
            createCone(.3f, .4f)
    ));
    auto coneMesh = resourceManager.getResource<ResourceMesh>("cone");
    

    auto objMonkey = loadObj("../assets/models/monkey/out/monkey.obj", resourceManager, "obj_monkey").get();
    auto objCube = loadObj("../assets/models/cube/out/cube.obj", resourceManager, "obj_cube").get();
    auto objSimplePlane = loadObj("../assets/models/simple_plane/out/simple_plane.obj", resourceManager, "obj_simple_plane").get();

    auto ref = resourceManager.getResourcesByType<ResourceMesh>();
    vkEngine.loadMeshes(ref);

    auto textureDefault = resourceManager.load<ResourceTexture>("default", ResourceTexture::ResourceTexturePixel{0, 255, 0});
    auto textureTexture = resourceManager.load<ResourceTexture>("texture", "../assets/textures/texture_raw.ppm");
    auto textures = resourceManager.getResourcesByType<ResourceTexture>();
    vkEngine.loadTextures(textures);


    auto& camera = scene.createEntity("main_camera");
    camera.addComponent<ComponentCamera>();
    camera.addComponent<ComponentTransform>();
    camera.addComponent<CompoenentMovement>();

    auto& mesh1 = scene.createEntity();
    mesh1.addComponent<ComponentMeshRenderer>(objSimplePlane, textureDefault.get());
    mesh1.addComponent<ComponentTransform>()->setPosition({0.f, -0.5f, -5.5f});
    // mesh1.addComponent<ComponentAny>([](ComponentAny* comp, float deltaTime){
    //     auto transform = comp->getOwner()->getComponent<ComponentTransform>();
    //     const float angle = 3.141f * deltaTime / 2;
    //     transform->rotate(angle, glm::vec3(0.f, 1.f, 1.f));
    // });

    auto& mesh2 = scene.createEntity();
    mesh2.addComponent<ComponentMeshRenderer>(cubeMesh, textureTexture.get());
    mesh2.addComponent<ComponentTransform>()->setPosition({0.f, 0.f, -10.5f});
    mesh2.addComponent<ComponentAny>([](ComponentAny* comp, float deltaTime){
        auto transform = comp->getOwner()->getComponent<ComponentTransform>();
        const float angle = 3.141f * deltaTime / 2;
        transform->rotate(angle, glm::vec3(0.f, 1.f, 0.f));
    });

    auto& mesh3 = scene.createEntity();
    mesh3.addComponent<ComponentMeshRenderer>(coneMesh, textureTexture.get());
    mesh3.addComponent<ComponentTransform>()->setPosition({-.4f, 0.f, -10.5f});
    mesh3.addComponent<ComponentAny>([](ComponentAny* comp, float deltaTime){
        auto transform = comp->getOwner()->getComponent<ComponentTransform>();
        const float angle = 3.141f * deltaTime / 2;
        transform->rotate(angle, glm::vec3(1.f, 1.f, 1.f));
    });
}

void App::init()
{
    loadScene(vkEngine, resourceManager, scene);

    vkEngine.initBuffers(scene.getEntities());
    vkEngine.init();

    vkEngine.setResourceManager(&resourceManager);

    scene.initialize();
}