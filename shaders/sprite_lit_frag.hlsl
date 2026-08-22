struct PSInput
{
    float4 position : SV_POSITION;
    float3 color : COLOR;
    float2 uv : TEXCOORD0;
    float glowIntensity : TEXCOORD1;
    float2 localUV : TEXCOORD2;
    float3 worldPos : TEXCOORD3;
};

[[vk::binding(0, 1)]] Texture2D diffuseTexture : register(t0);
[[vk::binding(0, 1)]] SamplerState diffuseSampler : register(s0);

#define AELLO_PERFRAME_HAS_LIGHT_COUNT
#include "Engine/PerFrame.hlsli"

#define AELLO_LIGHTBUFFER_STRUCTURED
#define AELLO_LIGHTBUFFER_HAS_SHADOW_ARRAYS
#include "Engine/Light.hlsli"

#include "Engine/Common.hlsli"
#include "Engine/BillboardLighting.hlsli"

float4 main(PSInput input) : SV_TARGET
{
    float4 texSample = diffuseTexture.Sample(diffuseSampler, input.uv);

    float3 lighting = float3(0.18, 0.18, 0.22);

    // Billboards have no real geometric normal; approximate with the
    // camera-facing direction for the shadow bias's slope scaling.
    float3 normal = billboardNormal();

    for (uint i = 0; i < lightCount; ++i) {
        Light light = LightBuffer[i];
        if (uint(light.positionOrDirection.w) != AELLO_LIGHT_TYPE_POINT) {
            continue;
        }

        float3 lightPos = light.positionOrDirection.xyz;

        // Brightness falloff uses XY-only distance - lights sit above the
        // ground, so a full-3D distance would dim a directly-lit spot.
        float dist = length(lightPos.xy - input.worldPos.xy);
        float atten = saturate(1.0 - dist / max(light.radius, 0.0001));
        atten *= atten;

        float shadow = sampleCubeShadow(light.shadowIndex, input.worldPos, lightPos, normal);

        lighting += shadow * light.color.rgb * light.intensity * atten;
    }

    float variation = noise(input.uv * 5.0) * 0.08 +
                      noise(input.localUV * 20.0) * (0.02 + input.glowIntensity * 0.005);
    float3 variedColor = input.color * texSample.rgb * (0.95 + variation) * lighting;
    return float4(variedColor, texSample.a);
}
