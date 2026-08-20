struct VSInput
{
    float3 position : POSITION;
    float3 color : COLOR;
    float2 uv : TEXCOORD0;
    float glowIntensity : TEXCOORD1;
    float2 localUV : TEXCOORD2;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float3 color : COLOR;
    float2 uv : TEXCOORD0;
    float glowIntensity : TEXCOORD1;
    float2 localUV : TEXCOORD2;
    float3 worldPos : TEXCOORD3;
    // Every floor/wall tile is a perfectly flat quad dead-on to the
    // orthographic top-down camera - there's no varying per-vertex surface
    // orientation to derive, so normal/tangent are just fixed constants
    // (not a new vertex attribute) rather than baked-and-interpolated like a
    // real 3D mesh would need. tangent = world +X, matching this quad's own
    // localUV.x increasing in the world +X direction (see AelloEngine's
    // Renderer/Renderable/SpriteRenderable.cpp's writeCorners()).
    float3 normal : TEXCOORD4;
    float3 tangent : TEXCOORD5;
};

// Must declare the identical CameraBuffer layout as floor_lit_frag.hlsl.
#define AELLO_PERFRAME_HAS_LIGHT_COUNT
#include "Engine/PerFrame.hlsli"

[[vk::push_constant]]
cbuffer PerObjectConstants
{
    #include "Engine/PerObject.hlsli"
};

VSOutput main(VSInput input)
{
    VSOutput output;
    float3 worldPos = mul(worldMatrix, float4(input.position, 1.0)).xyz;
    output.position = mul(proj, mul(view, float4(worldPos, 1.0)));
    output.color = input.color;
    output.uv = input.uv;
    output.glowIntensity = input.glowIntensity;
    output.localUV = input.localUV;
    output.worldPos = worldPos;
    // Normal/tangent are fixed local-space constants for a flat floor tile
    // (see VSOutput's own comment) - rotated by worldMatrix's upper 3x3 so a
    // rotated tile still lights correctly, same as any rotation-only rigid
    // transform (no non-uniform scale in worldMatrix, so no inverse-transpose
    // is needed).
    output.normal = normalize(mul((float3x3)worldMatrix, float3(0.0, 0.0, 1.0)));
    output.tangent = normalize(mul((float3x3)worldMatrix, float3(1.0, 0.0, 0.0)));
    return output;
}
