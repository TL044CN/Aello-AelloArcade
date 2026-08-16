struct PSInput
{
    float4 position : SV_POSITION;
    float3 color : COLOR;
    float2 uv : TEXCOORD0;
    float glowIntensity : TEXCOORD1;
    float2 localUV : TEXCOORD2;
};

// Every RSprite samples a texture now - a flat-tinted sprite (this brick
// shader's own `color` variation/glow effect) just uses a tiny solid-white
// texture by default, so the existing look is unchanged unless real brick art
// is supplied.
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

    // Use rectangular distance (distance from edges) instead of radial
    // This keeps the brick shape rectangular. Deliberately localUV, not uv -
    // uv may be an atlas sub-region's remapped coordinates (a tiny sliver of
    // the full [0,1] range), which would make every pixel read as "near the
    // edge" and collapse the whole quad into the glow branch below. localUV
    // is always the raw, unmapped [0,1] corner pattern regardless of which
    // atlas region uv samples from - see vertex_shader.hlsl's own comment.
    float2 centered = abs(input.localUV - 0.5) * 2.0; // 0 at center, 1 at edges
    float distFromEdge = max(centered.x, centered.y); // Box distance: 0 at center, 1 at edge

    // Radial (Euclidean) distance from center - used only for the glow band
    // below, so it reads as a soft rounded halo instead of tracing the
    // brick's own rectangular silhouette outward.
    float radialDist = length(centered);

    // Inner brick region (0 to 0.7) - solid rectangular brick with color variation
    float innerBound = 0.7;
    float glowStart = 0.7;
    float glowEnd = 1.3;

    if (distFromEdge < innerBound)
    {
        // Add subtle color variation to the brick interior
        float variation = noise(input.uv * 5.0) * 0.15 + noise(input.uv * 20.0) * 0.05;
        float3 variedColor = input.color * texSample.rgb * (0.9 + variation);
        return float4(variedColor, texSample.a);
    }
    else if (radialDist < glowEnd)
    {
        // Flat emissive glow - a solid tint fading smoothly outward, never
        // sampling the brick texture. Sampling texSample here used to
        // stretch/echo the brick art into the padding region added by
        // RSprite::setRenderScale() instead of reading as a plain glow.
        float glowFactor = 1.0 - smoothstep(glowStart, glowEnd, radialDist);
        float alpha = glowFactor * input.glowIntensity * 0.8;
        float3 glowColor = input.color * (1.5 + input.glowIntensity * 2.0);
        return float4(glowColor, alpha);
    }
    else
    {
        // Beyond glow radius - fully transparent
        discard;
        return float4(0, 0, 0, 0);
    }
}
