struct PSInput
{
    float4 position : SV_POSITION;
    float3 color : COLOR;
    float2 uv : TEXCOORD0;
    float glowIntensity : TEXCOORD1;
    float2 localUV : TEXCOORD2;
    float3 worldPos : TEXCOORD3;
    float3 normal : TEXCOORD4;
    float3 tangent : TEXCOORD5;
};

[[vk::binding(0, 1)]] Texture2D diffuseTexture : register(t0);
[[vk::binding(0, 1)]] SamplerState diffuseSampler : register(s0);
[[vk::binding(1, 1)]] Texture2D NormalMap : register(t1);
[[vk::binding(1, 1)]] SamplerState NormalMapSampler : register(s1);

#define AELLO_PERFRAME_HAS_LIGHT_COUNT
#include "Engine/PerFrame.hlsli"

#define AELLO_LIGHTBUFFER_STRUCTURED
#define AELLO_LIGHTBUFFER_HAS_SHADOW_ARRAYS
#include "Engine/Light.hlsli"

#include "Engine/Common.hlsli"

// Perturbs the (constant, per-quad) world normal by the sampled NormalMap -
// adapted from AelloTest/shaders/lit_shadow_frag.hlsl's buildWorldNormal().
// No Gram-Schmidt re-orthogonalization needed: normal/tangent are the same
// fixed (0,0,1)/(1,0,0) constants for every vertex of every floor/wall tile
// (see floor_lit_vert.hlsl), never interpolated from differing per-vertex
// values.
float3 buildWorldNormal(float3 worldNormal, float3 worldTangent, float2 uv)
{
    float3 normal = normalize(worldNormal);
    float3 tangent = normalize(worldTangent);
    float3 bitangent = -cross(normal, tangent);

    float3 sampledNormal = NormalMap.Sample(NormalMapSampler, uv).rgb * 2.0 - 1.0;
    // cobble_tileset_normal.png's own relief is fairly subtle at this
    // resolution (measured tangent-space XY range ~+-0.3 at the cobble.floor
    // tile) - scaling the XY tilt before renormalizing exaggerates the bump
    // so it reads clearly as directional/bumpy shading instead of blending
    // into the unrelated per-pixel noise() shimmer applied in main() below.
    const float kNormalIntensity = 2.5;
    sampledNormal.xy *= kNormalIntensity;
    return normalize(sampledNormal.x * tangent + sampledNormal.y * bitangent + sampledNormal.z * normal);
}

float4 main(PSInput input) : SV_TARGET
{
    float4 texSample = diffuseTexture.Sample(diffuseSampler, input.uv);
    float3 normal = buildWorldNormal(input.normal, input.tangent, input.uv);

    float3 lighting = float3(0.18, 0.18, 0.22);

    for (uint i = 0; i < lightCount; ++i) {
        Light light = LightBuffer[i];
        if (uint(light.positionOrDirection.w) != AELLO_LIGHT_TYPE_POINT) {
            continue;
        }

        float3 lightPos = light.positionOrDirection.xyz;
        float3 toLight = lightPos - input.worldPos;
        float dist = length(toLight);
        float3 lightDir = toLight / max(dist, 0.0001);

        // Brightness falloff uses XY-only distance, not the full 3D `dist`
        // above (kept 3D only for lightDir).
        float attenDist = length(lightPos.xy - input.worldPos.xy);
        float atten = saturate(1.0 - attenDist / max(light.radius, 0.0001));
        atten *= atten;

        float diffuse = max(dot(normal, lightDir), 0.0);
        float shadow = sampleCubeShadow(light.shadowIndex, input.worldPos, lightPos, normal);

        lighting += shadow * light.color.rgb * light.intensity * diffuse * atten;
    }

    float variation = noise(input.uv * 5.0) * 0.08 +
                      noise(input.localUV * 20.0) * (0.02 + input.glowIntensity * 0.005);
    float3 finalColor = input.color * texSample.rgb * (0.95 + variation) * lighting;
    return float4(finalColor, texSample.a);
}
