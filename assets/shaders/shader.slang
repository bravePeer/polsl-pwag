[Flags]
enum VertexFlags
{
    None,
    UseOnlyColor,
    UseOnlyTexture,
    RedAll
};

struct VertexInput
{
    float3 inPosition;
    float3 inColor;
    float2 texCoord;
};

// struct FrameUbo {
//     float4x4 view;
//     float4x4 proj;
//     float4x4 cameraPos;
//     
// }

struct UniformBuffer {
    float4x4 model;
    float4x4 view;
    float4x4 proj;
};

struct PushConstant
{
    VertexFlags flags;
    uint32_t materialIndex;
};

struct VertexOutput {
    float3 color;
    float4 pos : SV_Position;
    float2 texCoord;
};

[push_constant]
PushConstant pc;

[[vk::binding(0, 0)]]
ConstantBuffer<UniformBuffer> ubo;

struct MaterialUbo {
    float4 colorDiffuse;
    float3 colorSpecular;
    float colorShiness;
    float3 colorAmbient;
    float padding;
};

[[vk::binding(1, 0)]]
StructuredBuffer<MaterialUbo> materialUbo;

[[vk::binding(0, 1)]]
Sampler2D texture;

[shader("vertex")]
VertexOutput vertMain(VertexInput inVert) {
    VertexOutput output;
    output.pos = mul(ubo.proj, mul(ubo.view, mul(ubo.model, float4(inVert.inPosition, 1.0))));
    output.color = inVert.inColor;
    output.texCoord = inVert.texCoord;
    return output;
}

[shader("fragment")]
float4 fragMain(VertexOutput inVert) : SV_Target
{
    if (pc.flags & VertexFlags::UseOnlyColor)
    {
        return materialUbo[pc.materialIndex].colorDiffuse * float4(inVert.color, 1.0);
    }
    else if (pc.flags & VertexFlags::RedAll)
    {
        return float4(1., 0., 0., 1.0);
    }
    else if (pc.flags & VertexFlags::UseOnlyTexture)
    {
        return texture.Sample(inVert.texCoord);
    }
    else
    {
        return materialUbo[pc.materialIndex].colorDiffuse * float4(texture.Sample(inVert.texCoord).rgb, 1.0);
    }
}