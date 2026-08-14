struct PSInput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};

// Pushed once per RText draw - one tint shared by every glyph in the string, same
// "single push-constant color" convention as screen_quad_solid_frag.hlsl.
[[vk::push_constant]]
cbuffer TextPushConstants
{
    float4 tint;
};

[[vk::binding(0, 1)]] Texture2D glyphAtlas : register(t0);
[[vk::binding(0, 1)]] SamplerState glyphSampler : register(s0);

float4 main(PSInput input) : SV_TARGET
{
    // The atlas is R8 coverage (how much of this pixel the glyph's outline covers),
    // not a color - modulate the tint's alpha by it for correctly anti-aliased edges.
    float coverage = glyphAtlas.Sample(glyphSampler, input.uv).r;
    return float4(tint.rgb, tint.a * coverage);
}
