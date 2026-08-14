struct VSInput
{
    float3 position : POSITION;
    float3 color : COLOR;
    float2 uv : TEXCOORD0;
    float glowIntensity : TEXCOORD1;
    // Raw [0,1] quad-local UV, always the unmapped corner pattern regardless
    // of which atlas region `uv` above samples - see fragment_shader.hlsl's
    // own comment on why shape/glow math needs this instead of `uv`.
    float2 localUV : TEXCOORD2;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float3 color : COLOR;
    float2 uv : TEXCOORD0;
    float glowIntensity : TEXCOORD1;
    float2 localUV : TEXCOORD2;
    // input.position is already world-space (RSprite bakes world-space
    // vertex positions directly, no model matrix in this pipeline) - passed
    // through unchanged so sprite_lit_frag.hlsl can compute per-pixel
    // distance to each point light.
    float3 worldPos : TEXCOORD3;
};

// Reserved engine convention: set=0, binding=0 must be named "CameraBuffer" -
// the engine fills it in automatically once per frame from the active ICamera
// (see Aello::IPipeline::updateCameraBuffer). cameraRight/cameraUp are included
// pre-derived so billboard shaders don't need to re-derive them from view by hand.
cbuffer CameraBuffer : register(b0)
{
    column_major float4x4 view;
    column_major float4x4 proj;
    float3 cameraRight;
    float _padRight;
    float3 cameraUp;
    float _padUp;
};

VSOutput main(VSInput input)
{
    VSOutput output;
    output.position = mul(proj, mul(view, float4(input.position, 1.0)));
    output.color = input.color;
    output.uv = input.uv;
    output.glowIntensity = input.glowIntensity;
    output.localUV = input.localUV;
    output.worldPos = input.position;
    return output;
}
