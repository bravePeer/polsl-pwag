#pragma once
#include <vulkan/vulkan_raii.hpp>

///@todo remove not necessary
#include <iostream>
#include <stdexcept>
#include <cstdlib>
#include <map>
#include <fstream>
#include <chrono>
#include <functional>
#include <optional>


struct WindowProvider
{
    std::vector<const char*> instanceExtensions;
    std::function<std::pair<int,int>()> getFramebufferSize;
    std::function<VkSurfaceKHR(VkInstance)> createSurface;
};

class VulkanDevice
{
public:
     explicit VulkanDevice(WindowProvider& windowProvider)
    : windowProvider(windowProvider)
    {
        if (!windowProvider.getFramebufferSize || !windowProvider.createSurface)
        {
            throw std::invalid_argument("WindowProvider: missing callback");
        }
        
        createInstance();     
        createSurface();      
        pickPhysicalDevice(); 
        createLogicalDevice();
        createCommandPool();
    }

    void createInstance()
    {
        dumpAvailableExtensions();
        constexpr vk::ApplicationInfo appInfo{
            .pApplicationName   = "Hello Triangle",
            .applicationVersion = VK_MAKE_VERSION( 1, 0, 0 ),
            .pEngineName        = "No Engine",
            .engineVersion      = VK_MAKE_VERSION( 1, 0, 0 ),
            .apiVersion         = vk::ApiVersion14
        };

        // Get the required instance extensions from GLFW.
        // Check if the required GLFW extensions are supported by the Vulkan implementation.
        auto extensionProperties = context.enumerateInstanceExtensionProperties();

        for(auto extension : windowProvider.instanceExtensions)
        {
            if (std::ranges::none_of(
                    extensionProperties,
                    [extension](auto const& extensionProperty)
                    { return strcmp(extensionProperty.extensionName, extension) == 0; 
                }))
            {
                throw std::runtime_error("Required instance extension not supported: " + std::string(extension));
            }
        }
        
        /// Validation layers
        std::vector<const char*> requiredLayers;
        if(enableValidationLayers)
        {
            requiredLayers.assign(validationLayers.begin(), validationLayers.end());
        }

        auto layerProperties = context.enumerateInstanceLayerProperties();
        auto unsupportedLayerIt = std::ranges::find_if(
            requiredLayers,
		    [&layerProperties](auto const &requiredLayer) {
			    return std::ranges::none_of(
                    layerProperties,
                    [requiredLayer](auto const &layerProperty) { 
                        return strcmp(layerProperty.layerName, requiredLayer) == 0; 
                    });
		    });

        if(unsupportedLayerIt != requiredLayers.end())
        {
            throw std::runtime_error("Required layer not supported: " + std::string(*unsupportedLayerIt));
        }

        /// Extensions
        auto requiredExtensions = windowProvider.instanceExtensions;

        // auto extensionProperties = context.enumerateInstanceExtensionProperties();
        auto unsupportedPropertyIt = std::ranges::find_if(
            requiredExtensions, 
            [&extensionProperties](auto const &requiredExtension){
                return std::ranges::none_of(
                    extensionProperties, 
                    [requiredExtension](auto const &extensionProperty){
                        return strcmp(extensionProperty.extensionName, requiredExtension) == 0;
                    });
            });

        if(unsupportedPropertyIt != requiredExtensions.end())
        {
            throw std::runtime_error("Required extension not supported: " + std::string(*unsupportedPropertyIt));
        }

        vk::InstanceCreateInfo createInfo{
            .pApplicationInfo = &appInfo,
            .enabledLayerCount = static_cast<uint32_t>(requiredLayers.size()),
            .ppEnabledLayerNames = requiredLayers.data(),
            .enabledExtensionCount = static_cast<uint32_t>(requiredExtensions.size()),
            .ppEnabledExtensionNames = requiredExtensions.data()
        };

        instance = vk::raii::Instance(context, createInfo);
    }

    void pickPhysicalDevice()
    {
        std::vector<vk::raii::PhysicalDevice> physicalDevices = instance.enumeratePhysicalDevices();
        auto const devIter = std::ranges::find_if(physicalDevices, 
            [&](const auto& phyDevice){ 
                return isDeviceSuitable(phyDevice); 
            }
        );
        if ( devIter == physicalDevices.end() )
        {
            throw std::runtime_error( "failed to find a suitable GPU!" );
        }
        physicalDevice = *devIter;
    }

    void createLogicalDevice()
    {
        // find the index of the first queue family that supports graphics
        std::vector<vk::QueueFamilyProperties> queueFamilyProperties = physicalDevice.getQueueFamilyProperties();

        // get the first index into queueFamilyProperties which supports both graphics and present
        queueIndex = ~0u;
        for (uint32_t qfpIndex = 0; qfpIndex < queueFamilyProperties.size(); qfpIndex++)
        {
            if ((queueFamilyProperties[qfpIndex].queueFlags & vk::QueueFlagBits::eGraphics) &&
                physicalDevice.getSurfaceSupportKHR(qfpIndex, *surface))
            {
                // found a queue family that supports both graphics and present
                queueIndex = qfpIndex;
                break;
            }
        }

        if (queueIndex == ~0u)
        {
            throw std::runtime_error("Could not find a queue for graphics and present -> terminating");
        }

        // query for Vulkan 1.3 features
        vk::StructureChain<
            vk::PhysicalDeviceFeatures2,
            vk::PhysicalDeviceVulkan11Features,
            vk::PhysicalDeviceVulkan13Features,
            vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT> 
            featureChain = {
                {.features = {.samplerAnisotropy = true }},                                    // vk::PhysicalDeviceFeatures2
                {.shaderDrawParameters = true},        // vk::PhysicalDeviceVulkan11Features
                {.synchronization2 = true, .dynamicRendering = true},            // vk::PhysicalDeviceVulkan13Features
                {.extendedDynamicState = true}         // vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT
            };

        // Create a Device
        float queuePriority = 0.5f;
        vk::DeviceQueueCreateInfo deviceQueueCreateInfo{
            .queueFamilyIndex = queueIndex, 
            .queueCount = 1, 
            .pQueuePriorities = &queuePriority
        };
        vk::DeviceCreateInfo deviceCreateInfo{
            .pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>(),
            .queueCreateInfoCount    = 1,
            .pQueueCreateInfos       = &deviceQueueCreateInfo,
            .enabledExtensionCount   = static_cast<uint32_t>(requiredDeviceExtension.size()),
            .ppEnabledExtensionNames = requiredDeviceExtension.data()
        };

        device = vk::raii::Device(physicalDevice, deviceCreateInfo);
        queue  = vk::raii::Queue(device, queueIndex, 0);
    }

    void createSurface()
    {
        VkSurfaceKHR tmpSurface = windowProvider.createSurface(*instance);
        surface = vk::raii::SurfaceKHR(instance, tmpSurface);
    }

    void createCommandPool()
    {
        vk::CommandPoolCreateInfo poolInfo{
            .flags            = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
            .queueFamilyIndex = queueIndex
        };

        commandPool = vk::raii::CommandPool(device, poolInfo);
    }

    void waitIdle()
    {
        device.waitIdle();
    }

    vk::raii::Device& getDevice()
    {
        return device;
    }

    vk::raii::PhysicalDevice& getPhysicalDevice()
    {
        return physicalDevice;
    }

    vk::raii::SurfaceKHR& getSurface()
    {
        return surface;
    }

    vk::raii::CommandPool& getCommandPool()
    {
        return commandPool;
    }

    vk::raii::Queue& getQueue()
    {
        return queue;
    }

private:
    WindowProvider& windowProvider;
    vk::raii::Context context;
    vk::raii::Instance instance = nullptr;
    vk::raii::Device device = nullptr;
    vk::raii::PhysicalDevice physicalDevice = nullptr;
    vk::raii::SurfaceKHR surface = nullptr;
    vk::raii::CommandPool commandPool = nullptr;
    vk::raii::Queue queue = nullptr;
    uint32_t queueIndex;

    std::vector<const char*> requiredDeviceExtension = {vk::KHRSwapchainExtensionName};

    /// @todo Use logger
    void dumpAvailableExtensions()
    {
        std::cout << "Available extensions: \n";
        auto extensions = context.enumerateInstanceExtensionProperties();
        for(const auto& extension : extensions)
        {
            std::cout << "\t " << extension.extensionName << "\n";
        }
    }

    bool isDeviceSuitable(vk::raii::PhysicalDevice const & physicalDevice)
    {
        // Check if the physicalDevice supports the Vulkan 1.3 API version
        bool supportsVulkan1_3 = physicalDevice.getProperties().apiVersion >= vk::ApiVersion13;

        // Check if any of the queue families support graphics operations
        auto queueFamilies    = physicalDevice.getQueueFamilyProperties();
        bool supportsGraphics = std::ranges::any_of( queueFamilies, []( auto const & qfp ) { return !!( qfp.queueFlags & vk::QueueFlagBits::eGraphics ); } );

        // Check if all required physicalDevice extensions are available
        auto availableDeviceExtensions = physicalDevice.enumerateDeviceExtensionProperties();
        bool supportsAllRequiredExtensions = std::ranges::all_of(
            requiredDeviceExtension,
            [&availableDeviceExtensions](auto const & requiredDeviceExtension) {
                return std::ranges::any_of(
                    availableDeviceExtensions,
                    [requiredDeviceExtension](auto const & availableDeviceExtension) {
                        return strcmp( availableDeviceExtension.extensionName, requiredDeviceExtension ) == 0; 
                    }
                );
            } 
        );

        // Check if the physicalDevice supports the required features (shader draw parameters, dynamic rendering and extended dynamic state)
        auto features = physicalDevice.template getFeatures2<
            vk::PhysicalDeviceFeatures2,
            vk::PhysicalDeviceVulkan11Features,
            vk::PhysicalDeviceVulkan13Features,
            vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT
            >();

        bool supportsRequiredFeatures = 
            features.template get<vk::PhysicalDeviceVulkan11Features>().shaderDrawParameters 
            && features.template get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering
            && features.template get<vk::PhysicalDeviceVulkan13Features>().synchronization2
            && features.template get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState;
                                

        // Return true if the physicalDevice meets all the criteria
        return supportsVulkan1_3 && supportsGraphics && supportsAllRequiredExtensions && supportsRequiredFeatures;
    }
};