struct PSInput
{
    float4 position : SV_POSITION;
    float3 color : COLOR;
    float2 uv : TEXCOORD0;
    float glowIntensity : TEXCOORD1;
};

// Every RSprite samples a texture now - a flat-tinted sprite (Breakout's
// paddle/ball/bricks) just uses a tiny solid-white texture, so `color` alone
// still fully determines the visible color, unchanged from before this was
// added; a real sprite (RPG's characters/tiles) supplies actual art here.
[[vk::binding(0, 1)]] Texture2D diffuseTexture : register(t0);
[[vk::binding(0, 1)]] SamplerState diffuseSampler : register(s0);

// Simple noise function for color variation
float noise(float2 uv)
{
    return frac(sin(dot(uv, float2(12.9898, 78.233))) * 43758.5453);
}

float4 main(PSInput input) : SV_TARGET
{
    float4 texSample = diffuseTexture.Sample(diffuseSampler, input.uv);

    // Solid sprite - no glow effect, just slight color variation
    float variation = noise(input.uv * 5.0) * 0.08 + noise(input.uv * 20.0) * 0.02;
    float3 variedColor = input.color * texSample.rgb * (0.95 + variation);
    return float4(variedColor, texSample.a);
}
