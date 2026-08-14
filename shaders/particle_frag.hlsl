struct PSInput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
};

[[vk::binding(0, 1)]] Texture2D diffuseTexture : register(t0);
[[vk::binding(0, 1)]] SamplerState diffuseSampler : register(s0);

// Texture alpha times the per-instance color's own alpha (rather than either alone)
// gives the sprite's own soft/round edge (a square quad sampling a circular alpha
// falloff) AND the size/color-over-lifetime fade (see
// Aello::RParticleEmitter::writeInstanceData()) their combined intended effect.
float4 main(PSInput input) : SV_TARGET
{
    float4 sample = diffuseTexture.Sample(diffuseSampler, input.uv);
    return float4(sample.rgb * input.color.rgb, sample.a * input.color.a);
}
