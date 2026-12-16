[Flags]
enum VertexFlags
{
    None,
    UseOnlyColor,
    UseOnlyTexture,
    RedAll
};

enum LightType : uint
{
    Directional,
    Point,
    Spotlight
};

struct VertexInput
{
    float3 position;
    float3 normal;
    float2 texCoord;
};

struct VertexOutput {
    float4 pos : SV_Position;
    float3 normal;
    float2 texCoord;
    float3 fragPos;
};

struct PushConstant
{
    VertexFlags flags;
    uint32_t materialIndex;
};

struct UboFrame {
    float4x4 view;
    float4x4 proj;
    float3 cameraPos;

    uint lightCount;

    /* Directional light */
    float3 sunPosition;
    float sunIntensity;
    float3 sunColor;
    float ambientStrength;
    float3 sunDirection;
};

struct UboMaterial {
    float4 colorDiffuse;
    float3 colorSpecular;
    float colorShiness;
    float3 colorAmbient;
    float padding;
};

struct UboLight {
    float3 position;
    LightType type;
    float3 color;
    float intensity;
    float3 direction;
    float range;
};

struct UboModel {
    float4x4 model;
    float4x4 normalMatrix;
};

[push_constant]
PushConstant pc;

[[vk::binding(0, 0)]]
ConstantBuffer<UboFrame> uboFrame;

[[vk::binding(1, 0)]]
StructuredBuffer<UboMaterial> uboMaterial;

[[vk::binding(2, 0)]]
StructuredBuffer<UboLight> uboLight;

[[vk::binding(0, 1)]]
Sampler2D texture;

[[vk::binding(0, 2)]]
ConstantBuffer<UboModel> uboModel;

[shader("vertex")]
VertexOutput vertMain(VertexInput inVert) {
    VertexOutput output;
    output.pos = mul(uboFrame.proj, mul(uboFrame.view, mul(uboModel.model, float4(inVert.position, 1.0))));
    
    output.normal = mul((float3x3)uboModel.normalMatrix, inVert.normal);

    output.texCoord = inVert.texCoord;
    output.fragPos = (mul(uboModel.model, float4(inVert.position, 1.f))).xyz;
    return output;
}



float3 calculateLight(VertexOutput inVert, UboLight light, float3 albedo, UboMaterial material)
{
    float ambientStrength = uboFrame.ambientStrength;
    float3 lightColor = light.color * light.intensity;

    float3 normal = normalize(inVert.normal);
    float3 lightDirection = light.type == LightType::Directional ? normalize(-light.direction) : normalize(light.position - inVert.fragPos);
    float3 viewDirection = normalize(uboFrame.cameraPos - inVert.fragPos);

    // Ambient light
    float3 ambient = ambientStrength * lightColor;

    // Diffuse light
    float diff = max(dot(normal, lightDirection), 0.f);
    float3 diffuse = diff * lightColor;

    // Specular light
    float3 ref = reflect(-lightDirection, normal);
    float spec = diff > 0.f ? pow(max(dot(viewDirection, ref), 0.f), max(material.colorShiness, 1.f)) : 0.f;
    float3 specular = spec * lightColor;

    if (light.type != LightType::Directional)
    {
        const float constant = 1.f;
        const float linear = 0.09f;
        const float quadratic = 0.032f;

        float distance = length(light.position - inVert.fragPos);
        float attenution = 1.f / (constant + linear * distance + quadratic * (distance * distance));

        ambient *= attenution;
        diffuse *= attenution;
        specular *= attenution;
    }
    
    if (light.type == LightType::Spotlight)
    {
        const float innerCutOff = 0.91f;
        const float outerCutOff = 0.82f;

        float theta = dot(lightDirection, normalize(-light.direction));
        float epsilon = innerCutOff - outerCutOff;
        float intensity = clamp((theta - outerCutOff) / epsilon, 0.f, 1.f);

        diffuse *= intensity;
        specular *= intensity;
    }

    float3 color = (ambient + diffuse) * albedo + specular * material.colorSpecular;
    return color;
}

[ForceInline]
float3 calculateSunLight(VertexOutput inVert, float3 albedo, UboMaterial material)
{
    UboLight light = {};
    light.type = LightType::Directional;
    light.color = uboFrame.sunColor;
    light.intensity = uboFrame.sunIntensity;
    light.direction = uboFrame.sunDirection;

    return calculateLight(inVert, light, albedo, material);
}

[shader("fragment")]
float4 fragMain(VertexOutput inVert) : SV_Target
{
    // color = (ambient + diffuse) * Kd * texture  +  specular^Ns * Ks  (+ Ke)
    // Ke is not calculated

    UboMaterial material = uboMaterial[pc.materialIndex];
    float4 texColor = texture.Sample(inVert.texCoord);
    float3 albedo = material.colorDiffuse.rgb * texColor.rgb;

    float3 color = { 0.f, 0.f, 0.f };
    color += calculateSunLight(inVert, albedo, material);

    for (uint i = 0; i < uboFrame.lightCount; i++)
    {
        color += calculateLight(inVert, uboLight[i], albedo, material);
    }

    return float4(color, material.colorDiffuse.w * texColor.w);
}