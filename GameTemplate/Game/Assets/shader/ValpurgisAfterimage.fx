cbuffer SpriteConstants : register(b0)
{
    float4x4 mvp;
    float4 tint;
};

struct SpriteVertex
{
    float4 position : POSITION;
    float2 uv : TEXCOORD0;
};

struct Pixel
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};

Pixel VSMain(SpriteVertex vertex)
{
    Pixel output;
    output.position = mul(mvp, vertex.position);
    output.uv = vertex.uv;
    return output;
}

float SoftShape(float2 uv, float2 center, float2 radius)
{
    float2 offset = (uv - center) / radius;
    return 1.0 - smoothstep(0.42, 1.0, dot(offset, offset));
}

float4 PSMain(Pixel pixel) : SV_Target0
{
    float head = SoftShape(pixel.uv, float2(0.52, 0.24), float2(0.23, 0.16));
    float body = SoftShape(pixel.uv, float2(0.48, 0.50), float2(0.43, 0.26));
    float legs = SoftShape(pixel.uv, float2(0.40, 0.73), float2(0.40, 0.18));
    return float4(tint.rgb, tint.a * max(head, max(body, legs)));
}
