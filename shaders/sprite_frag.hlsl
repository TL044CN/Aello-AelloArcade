struct PSInput
{
    float4 position : SV_POSITION;
    float3 color : COLOR;
    float2 uv : TEXCOORD0;
    float glowIntensity : TEXCOORD1;
    float2 localUV : TEXCOORD2;
};

[[vk::binding(0, 1)]] Texture2D diffuseTexture : register(t0);
[[vk::binding(0, 1)]] SamplerState diffuseSampler : register(s0);

float noise(float2 uv)
{
    return frac(sin(dot(uv, float2(12.9898, 78.233))) * 43758.5453);
}

float4 main(PSInput input) : SV_TARGET
{
    float4 texSample = diffuseTexture.Sample(diffuseSampler, input.uv);

    float variation = noise(input.uv * 5.0) * 0.08 +
                      noise(input.localUV * 20.0) * (0.02 + input.glowIntensity * 0.005);
    float3 variedColor = input.color * texSample.rgb * (0.95 + variation);
    return float4(variedColor, texSample.a);
}
