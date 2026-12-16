#pragma once
#include "window/window.hpp"
#include "engine/engine.hpp"

#include "component/entity.hpp"
#include "component/component_camera.hpp"
#include "component/scene.hpp"

#include "resource/resource_manager.hpp"
#include "app/app_event_listener.hpp"
#include "engine/culling.hpp"
#include "physics/physics_engine.hpp"

class App
{
public:
    App(int width, int height, const char* title)
    : window(width, height, title, input),
      vkEngine(windowProvider),
      appWindowResize(vkEngine),
      appClose(shouldExit)
    {
        window.initWindowCallbacks();

    }
    
    App(const App&) = delete;

    ~App() = default;

    void init();

    void run()
    {
        frameLastTime = std::chrono::steady_clock::now();
        while (!window.shouldClose() && !shouldExit)
        {
            if(window.waitIfMinimize())
            {
                frameLastTime = std::chrono::steady_clock::now();
                continue;
            }

            updateTime();

            // Process inputs
            window.pollEvents();

            // Updates
            while(fixedFrameAccumulator >= fixedFrameDeltaTime)
            {
                fixedUpdate(fixedFrameDeltaTime);
                fixedFrameAccumulator -= fixedFrameDeltaTime;
            }

            update(deltaTimeDuration.count());

            render();
        }
    }

    void exit()
    {
        shouldExit = true;
    }

private:


    Input input;
    Window window;
    WindowProvider windowProvider={
        .instanceExtensions = window.getRequiredInstanceExtensions(),
        .getFramebufferSize = [this](){
            return window.getFrameBufferSize();
      },
      .createSurface = [this](VkInstance instance){
        return window.createSurface(instance);
      }
    };
    VulkanEngine vkEngine;
    AppWindowResize appWindowResize;

    ResourceManager resourceManager;
    SceneCulling culling;

    Scene scene;

    AppClose appClose;
    bool shouldExit = false;

    PhysicsEngine physics;

    std::chrono::time_point<std::chrono::steady_clock> fixedLastTime;
    std::chrono::time_point<std::chrono::steady_clock> frameLastTime;
    std::chrono::duration<float> deltaTimeDuration;
    const float fixedFrameDeltaTime = 1.f / 50.f; // 50 Hz
    float fixedFrameAccumulator = 0.f;
    const float frameMaxTime = 0.25f;

    void updateTime()
    {
        auto now = std::chrono::steady_clock::now();
        deltaTimeDuration = std::chrono::duration<float>(now - frameLastTime);
        frameLastTime = now;

        /// Fixed update
        float frameTime = std::min(deltaTimeDuration.count(), frameMaxTime);
        fixedFrameAccumulator += frameTime;
    }

    float getFps() const
    {
        return 1.f / deltaTimeDuration.count();
    }

    void fixedUpdate(const float deltaTime)
    {
        scene.fixedUpdate(deltaTime);

        physics.step(deltaTime);
    }

    void update(const float deltaTime)
    {
        scene.update(deltaTime);
        
        auto camera = scene.getEntityByName("main_camera");

        vkEngine.updateCamera(camera);
    }

    void render()
    {
        std::vector<Entity*> lightEntities = culling.getVisibleLights(scene);
        vkEngine.addLightEntities(lightEntities);
        std::vector<Entity*> visibleEntities = culling.getVisibleEntities(scene);
        vkEngine.addEntitiesToDraw(visibleEntities);
        vkEngine.drawFrame();
    }

    void initMainCamera()
    {
        Entity* entityWithCamera = scene.getEntityByName("main_camera");
        if(!entityWithCamera)
        {
            throw std::runtime_error("No camera on scene");
        }
        culling.setCamera(entityWithCamera->getComponent<ComponentCamera>());
    }
};
