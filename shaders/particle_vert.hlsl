struct VSInput
{
    float3 position : POSITION;
    float2 uv : TEXCOORD0;
    // Per-instance (binding=1, VK_VERTEX_INPUT_RATE_INSTANCE - see
    // PipelineDesc::withInstanceAttributeCount(3) at this shader's pipeline creation
    // site, Aello::ParticleDemoScene). Declared LAST, since instanceAttributeCount
    // counts from the end of this struct's reflected inputs.
    float3 instanceCenter : TEXCOORD1;
    float instanceSize : TEXCOORD2;
    float4 instanceColor : TEXCOORD3;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
};

// Reserved engine convention: set=0, binding=0 must be named "CameraBuffer" - the
// engine fills it in automatically once per frame from the active ICamera.
cbuffer CameraBuffer : register(b0)
{
    column_major float4x4 view;
    column_major float4x4 proj;
    float3 cameraRight;
    float _padRight;
    float3 cameraUp;
    float _padUp;
};

// The mesh itself is a shared unit quad in LOCAL space, centered at the origin (see
// Aello::RParticleEmitter::buildBuffers()) - instanceSize scales it and
// instanceCenter translates it per-particle, which is what lets every live particle
// draw in ONE instanced call instead of one draw call per particle. A dead/inactive
// slot has instanceSize == 0, collapsing it to nothing before it's even rasterized.
VSOutput main(VSInput input)
{
    VSOutput output;
    float3 worldPosition = input.position * input.instanceSize + input.instanceCenter;
    output.position = mul(proj, mul(view, float4(worldPosition, 1.0)));
    output.uv = input.uv;
    output.color = input.instanceColor;
    return output;
}
