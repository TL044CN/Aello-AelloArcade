struct VSInput
{
    float2 position : POSITION;
    float2 uv : TEXCOORD0;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};

// No camera/view/projection at all - input.position is already NDC, output directly as
// clip-space position. This is what makes this a screen-space primitive rather than a
// world-space one like textured_vert.hlsl (which multiplies by view/proj instead).
VSOutput main(VSInput input)
{
    VSOutput output;
    output.position = float4(input.position, 0.0, 1.0);
    output.uv = input.uv;
    return output;
}
