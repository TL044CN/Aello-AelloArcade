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

// One TextureCube per point-light shadow slot, matching Aello::kMaxPointLights
// (4) - separately-named bindings, not a texture array, since the engine's
// IPipeline::bindTexture() binds one texture per reflected name (see
// AelloTest/shaders/lit_shadow_frag.hlsl's own comment on this). Stores
// linear distance-to-light (see point_shadow_cast_frag.hlsl), not raw depth -
// a cubemap can't be hardware depth-compared per-face.
[[vk::binding(2, 1)]] TextureCube PointShadowMap0 : register(t2);
[[vk::binding(2, 1)]] SamplerState PointShadowMap0Sampler : register(s2);
[[vk::binding(3, 1)]] TextureCube PointShadowMap1 : register(t3);
[[vk::binding(3, 1)]] SamplerState PointShadowMap1Sampler : register(s3);
[[vk::binding(4, 1)]] TextureCube PointShadowMap2 : register(t4);
[[vk::binding(4, 1)]] SamplerState PointShadowMap2Sampler : register(s4);
[[vk::binding(5, 1)]] TextureCube PointShadowMap3 : register(t5);
[[vk::binding(5, 1)]] SamplerState PointShadowMap3Sampler : register(s5);

// Reserved engine convention: set=0, binding=1, named "LightBuffer" - see
// Aello::IPipeline::updateLightBuffer()'s doc comment.
// dirLightDirectionAndIntensity/dirLightColorAndHasDir are NOT optional
// (unlike lightSpaceMatrix/pointLightShadowFlags) - updateLightBuffer()
// unconditionally writes them and throws "Member not found" if omitted, even
// though this layer never populates LightSet::directional. lightSpaceMatrix
// stays omitted (directional-only, RPG has no directional shadow).
cbuffer LightBuffer : register(b1)
{
    float4 dirLightDirectionAndIntensity;
    float4 dirLightColorAndHasDir;
    float4 pointLightPositionsAndIntensity[4];
    float4 pointLightColorsAndRange[4];
    float4 pointLightCountAndPad;
    float4 pointLightShadowFlags;
};

// Simple noise function for color variation - matches sprite_lit_frag.hlsl's
// own, kept for a consistent look between materials.
float noise(float2 uv)
{
    return frac(sin(dot(uv, float2(12.9898, 78.233))) * 43758.5453);
}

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

// Shared basis for a point light's cubemap shadow lookup - adapted from
// AelloTest/shaders/lit_shadow_frag.hlsl's own pointShadowSampleBasis().
void pointShadowSampleBasis(float3 worldPos, float3 lightPos, out float3 dir, out float3 tangentDir,
                            out float3 bitangentDir, out float currentDistance)
{
    float3 toFragment = worldPos - lightPos;
    currentDistance = length(toFragment);
    dir = toFragment / max(currentDistance, 0.0001);

    float3 up = (abs(dir.y) > 0.99) ? float3(1.0, 0.0, 0.0) : float3(0.0, 1.0, 0.0);
    tangentDir = normalize(cross(up, dir));
    bitangentDir = cross(dir, tangentDir);
}

// Kept as 4 hand-duplicated functions (one per light slot) rather than one
// parameterized by texture/sampler - per lit_shadow_frag.hlsl's own
// documented reasoning: this project's shader build folds Texture/Sampler
// pairs into one combined binding based on usage AT THE CALL SITE, and
// routing through a function parameter risks breaking that.
float samplePointShadow0(float3 worldPos, float3 lightPos)
{
    float3 dir, tangentDir, bitangentDir;
    float currentDistance;
    pointShadowSampleBasis(worldPos, lightPos, dir, tangentDir, bitangentDir, currentDistance);

    float lit = 0.0;
    float2 offsets[4] = {float2(-1.0, -1.0), float2(1.0, -1.0), float2(-1.0, 1.0), float2(1.0, 1.0)};
    for (int i = 0; i < 4; ++i) {
        float3 sampleDir = dir + (tangentDir * offsets[i].x + bitangentDir * offsets[i].y) * 0.02;
        float storedDistance = PointShadowMap0.Sample(PointShadowMap0Sampler, sampleDir).r;
        lit += (currentDistance - 0.2) <= storedDistance ? 1.0 : 0.0;
    }
    return lit * 0.25;
}

float samplePointShadow1(float3 worldPos, float3 lightPos)
{
    float3 dir, tangentDir, bitangentDir;
    float currentDistance;
    pointShadowSampleBasis(worldPos, lightPos, dir, tangentDir, bitangentDir, currentDistance);

    float lit = 0.0;
    float2 offsets[4] = {float2(-1.0, -1.0), float2(1.0, -1.0), float2(-1.0, 1.0), float2(1.0, 1.0)};
    for (int i = 0; i < 4; ++i) {
        float3 sampleDir = dir + (tangentDir * offsets[i].x + bitangentDir * offsets[i].y) * 0.02;
        float storedDistance = PointShadowMap1.Sample(PointShadowMap1Sampler, sampleDir).r;
        lit += (currentDistance - 0.2) <= storedDistance ? 1.0 : 0.0;
    }
    return lit * 0.25;
}

float samplePointShadow2(float3 worldPos, float3 lightPos)
{
    float3 dir, tangentDir, bitangentDir;
    float currentDistance;
    pointShadowSampleBasis(worldPos, lightPos, dir, tangentDir, bitangentDir, currentDistance);

    float lit = 0.0;
    float2 offsets[4] = {float2(-1.0, -1.0), float2(1.0, -1.0), float2(-1.0, 1.0), float2(1.0, 1.0)};
    for (int i = 0; i < 4; ++i) {
        float3 sampleDir = dir + (tangentDir * offsets[i].x + bitangentDir * offsets[i].y) * 0.02;
        float storedDistance = PointShadowMap2.Sample(PointShadowMap2Sampler, sampleDir).r;
        lit += (currentDistance - 0.2) <= storedDistance ? 1.0 : 0.0;
    }
    return lit * 0.25;
}

float samplePointShadow3(float3 worldPos, float3 lightPos)
{
    float3 dir, tangentDir, bitangentDir;
    float currentDistance;
    pointShadowSampleBasis(worldPos, lightPos, dir, tangentDir, bitangentDir, currentDistance);

    float lit = 0.0;
    float2 offsets[4] = {float2(-1.0, -1.0), float2(1.0, -1.0), float2(-1.0, 1.0), float2(1.0, 1.0)};
    for (int i = 0; i < 4; ++i) {
        float3 sampleDir = dir + (tangentDir * offsets[i].x + bitangentDir * offsets[i].y) * 0.02;
        float storedDistance = PointShadowMap3.Sample(PointShadowMap3Sampler, sampleDir).r;
        lit += (currentDistance - 0.2) <= storedDistance ? 1.0 : 0.0;
    }
    return lit * 0.25;
}

float4 main(PSInput input) : SV_TARGET
{
    float4 texSample = diffuseTexture.Sample(diffuseSampler, input.uv);
    float3 normal = buildWorldNormal(input.normal, input.tangent, input.uv);

    // Flat ambient floor, same convention/value as sprite_lit_frag.hlsl - a
    // top-down scene has no meaningful directional "sun", so lighting is
    // ambient + point lights only.
    float3 lighting = float3(0.18, 0.18, 0.22);

    int pointCount = int(pointLightCountAndPad.x);
    for (int i = 0; i < 4; ++i) {
        if (i >= pointCount) break;

        float3 lightPos = pointLightPositionsAndIntensity[i].xyz;
        float intensity = pointLightPositionsAndIntensity[i].w;
        float3 lightColor = pointLightColorsAndRange[i].rgb;
        float range = pointLightColorsAndRange[i].a;

        float3 toLight = lightPos - input.worldPos;
        float dist = length(toLight);
        float3 lightDir = toLight / max(dist, 0.0001);

        // Brightness falloff uses XY-only distance, deliberately NOT the
        // full 3D `dist` above (that stays 3D only for lightDir - the real
        // per-pixel diffuse direction needs true 3D, unrelated to this) -
        // lights now sit well above the ground (kLightHeight, needed for
        // correct shadow-map geometry - see RpgLayer::onAttach()'s own
        // comment), so a full-3D attenuation distance can never go below
        // that height, making a directly-lit spot dimmer everywhere once the
        // light was raised for shadow-quality reasons. Only the stylized
        // "how bright" falloff reverts to the flatter 2D-game feel this had
        // before real shadows existed - shadow OCCLUSION (samplePointShadowN()
        // below) still correctly uses true 3D distance.
        float attenDist = length(lightPos.xy - input.worldPos.xy);
        float atten = saturate(1.0 - attenDist / max(range, 0.0001));
        atten *= atten;

        float diffuse = max(dot(normal, lightDir), 0.0);

        float shadow = 1.0;
        if (i == 0 && pointLightShadowFlags.x > 0.5) shadow = samplePointShadow0(input.worldPos, lightPos);
        else if (i == 1 && pointLightShadowFlags.y > 0.5) shadow = samplePointShadow1(input.worldPos, lightPos);
        else if (i == 2 && pointLightShadowFlags.z > 0.5) shadow = samplePointShadow2(input.worldPos, lightPos);
        else if (i == 3 && pointLightShadowFlags.w > 0.5) shadow = samplePointShadow3(input.worldPos, lightPos);

        lighting += shadow * lightColor * intensity * diffuse * atten;
    }

    float variation = noise(input.uv * 5.0) * 0.08 + noise(input.uv * 20.0) * 0.02;
    float3 finalColor = input.color * texSample.rgb * (0.95 + variation) * lighting;
    return float4(finalColor, texSample.a);
}
