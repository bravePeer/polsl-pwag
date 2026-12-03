#pragma once
#include <string>
#include <vulkan/vulkan_raii.hpp>
#include "engine/vulkan_device.hpp"
#include <span>
#include <stdexcept>
#include <vector>
#include "engine/shader_loader.hpp"

struct GraphicsPipelineConfig
{
    std::string shaderPath;
    vk::Format colorFormat = vk::Format::eUndefined;
    vk::Format depthFormat = vk::Format::eUndefined;
    std::span<const vk::DescriptorSetLayout> setLayouts;
    std::span<const vk::PushConstantRange> pushConstants;
    std::span<const vk::VertexInputBindingDescription> vertexBindings;
    std::span<const vk::VertexInputAttributeDescription> vertexAttributes;
    bool depthTest = false;
    bool blending = false;
    bool depthWrite = false;
    vk::CullModeFlags cullMode = vk::CullModeFlagBits::eBack;
};

class GraphicsPipeline
{
public:
    explicit GraphicsPipeline(VulkanDevice& vkDevice, const GraphicsPipelineConfig& config)
    {
        create(vkDevice, config);
    }

    const vk::raii::PipelineLayout& getPipelineLayout() const
    {
        return pipelineLayout;
    }

    const vk::raii::Pipeline& getPipeline() const
    {
        return pipeline;
    }

private:
    vk::raii::PipelineLayout pipelineLayout = nullptr;
    vk::raii::Pipeline pipeline = nullptr;
    
    void create(VulkanDevice& vkDevice, const GraphicsPipelineConfig& config)
    {
        validateConfig(config);

        ShaderLoader shaders(vkDevice.getDevice(), config.shaderPath);
        
        vk::PipelineVertexInputStateCreateInfo vertexInputInfo = {
            .vertexBindingDescriptionCount = static_cast<uint32_t>(config.vertexBindings.size()),
            .pVertexBindingDescriptions = config.vertexBindings.data(),
            .vertexAttributeDescriptionCount = static_cast<uint32_t>(config.vertexAttributes.size()),
            .pVertexAttributeDescriptions = config.vertexAttributes.data()
        };

        std::array<vk::DynamicState, 2> dynamicStates = {
            vk::DynamicState::eViewport, 
            vk::DynamicState::eScissor
        };
        vk::PipelineInputAssemblyStateCreateInfo inputAssembly{
            .topology = vk::PrimitiveTopology::eTriangleList
        };
        vk::PipelineDynamicStateCreateInfo dynamicState{
            .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
            .pDynamicStates = dynamicStates.data()
        };
        vk::PipelineViewportStateCreateInfo viewportState{
            .viewportCount = 1, 
            .scissorCount = 1, 
        };

        vk::PipelineRasterizationStateCreateInfo rasterizer{
            .depthClampEnable        = vk::False,
            .rasterizerDiscardEnable = vk::False,
            .polygonMode             = vk::PolygonMode::eFill,
            .cullMode                = config.cullMode,
            .frontFace               = vk::FrontFace::eCounterClockwise,
            .depthBiasEnable         = vk::False,
            .lineWidth               = 1.0f
        };

        vk::PipelineMultisampleStateCreateInfo multisampling{
            .rasterizationSamples = vk::SampleCountFlagBits::e1, 
            .sampleShadingEnable = vk::False
        };

        vk::PipelineColorBlendAttachmentState colorBlendAttachment{
            .blendEnable         = config.blending,
            .srcColorBlendFactor = vk::BlendFactor::eSrcAlpha,
            .dstColorBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
            .colorBlendOp        = vk::BlendOp::eAdd,
            .srcAlphaBlendFactor = vk::BlendFactor::eOne,
            .dstAlphaBlendFactor = vk::BlendFactor::eZero,
            .alphaBlendOp        = vk::BlendOp::eAdd,
            .colorWriteMask      = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
        };

        vk::PipelineColorBlendStateCreateInfo colorBlending{
            .logicOpEnable = vk::False,
            .logicOp = vk::LogicOp::eCopy, 
            .attachmentCount = 1, 
            .pAttachments = &colorBlendAttachment
        };
        
        vk::PipelineDepthStencilStateCreateInfo depthStencil = {
            .depthTestEnable = config.depthTest,
            .depthWriteEnable = config.depthWrite,
            .depthCompareOp = vk::CompareOp::eLess,
            .depthBoundsTestEnable = vk::False,
            .stencilTestEnable = vk::False
        };

        vk::PipelineLayoutCreateInfo pipelineLayoutInfo{ 
            .setLayoutCount = static_cast<uint32_t>(config.setLayouts.size()),
            .pSetLayouts = config.setLayouts.data(),
            .pushConstantRangeCount = static_cast<uint32_t>(config.pushConstants.size()),
            .pPushConstantRanges = config.pushConstants.data()
        };

        pipelineLayout = vk::raii::PipelineLayout(vkDevice.getDevice(), pipelineLayoutInfo);
        
        vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> pipelineCreateInfoChain = {
            {
                .stageCount          = static_cast<uint32_t>(shaders.getShaderStages().size()),
                .pStages             = shaders.getShaderStages().data(),
                .pVertexInputState   = &vertexInputInfo,
                .pInputAssemblyState = &inputAssembly,
                .pViewportState      = &viewportState,
                .pRasterizationState = &rasterizer,
                .pMultisampleState   = &multisampling,
                .pDepthStencilState  = &depthStencil,
                .pColorBlendState    = &colorBlending,
                .pDynamicState       = &dynamicState,
                .layout              = pipelineLayout,
                .renderPass          = nullptr
            },
            {
                .colorAttachmentCount = 1, 
                .pColorAttachmentFormats = &config.colorFormat,
                .depthAttachmentFormat = config.depthFormat
            }
        };

        pipeline = vk::raii::Pipeline(vkDevice.getDevice(), nullptr, 
            pipelineCreateInfoChain.get<vk::GraphicsPipelineCreateInfo>()
        );
    }

    void validateConfig(const GraphicsPipelineConfig& config)
    {
        if(config.shaderPath.empty())
        {
            throw std::runtime_error("Shader path empty!");
        }

        if(config.colorFormat == vk::Format::eUndefined)
        {
            throw std::runtime_error("Color format can not be undefined!");
        }

        if((config.depthTest || config.depthWrite) && config.depthFormat == vk::Format::eUndefined)
        {
            throw std::runtime_error("If depth test or depth write is set then depth format must be set!");
        }
    }
};