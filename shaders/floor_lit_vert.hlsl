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
    output.normal = float3(0.0, 0.0, 1.0);
    output.tangent = float3(1.0, 0.0, 0.0);
    return output;
}
