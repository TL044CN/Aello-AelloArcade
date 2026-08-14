struct VSInput
{
    float3 position : POSITION;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float3 worldPos : TEXCOORD0;
};

// Pushed per shadow-casting point light, once per face per shadow-cast draw -
// see Aello::ILayer::onShadowPass() and Aello::PointLight::computeFaceViewProjMatrices().
[[vk::push_constant]]
cbuffer PointShadowPushConstants
{
    column_major float4x4 faceViewProj;
    float3 lightPosition;
};

VSOutput main(VSInput input)
{
    VSOutput output;
    output.position = mul(faceViewProj, float4(input.position, 1.0));
    output.worldPos = input.position;
    return output;
}
