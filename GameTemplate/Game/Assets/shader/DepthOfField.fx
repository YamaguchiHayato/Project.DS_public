// ==============================================
// DepthOfField.fx  被写界深度(奥のぼけ)
//   ピントの距離より奥にある物ほど、ぼかした絵へ寄せる。手前はぼかさない(MV の奥のぼけに合わせる)。
//   距離は速度RTの z(PMX がカメラからの距離を書く)。0 は何も描かれていない所なので、いちばん奥とみなす。
//   パラメータは SetMulColor で渡す(RenderingEngine::SetDepthOfField)。
//     x: ピントの距離  y: ピントからぼけ始めるまでの奥行き  z: ぼけ始めてから最大になるまでの奥行き  w: 最大のぼけの濃さ(0〜1)
// ==============================================

cbuffer cb : register(b0)
{
    float4x4 g_mvp;
    float4 g_color;
};

Texture2D g_texColor : register(t0);    // メインの絵
Texture2D g_texVelocity : register(t1); // 速度RT(z: カメラからの距離)
Texture2D g_texBlurHalf : register(t2); // 1/2 にぼかした絵
Texture2D g_texBlurQuarter : register(t3); // 1/4 にぼかした絵
SamplerState g_sampler : register(s0);

struct VS_OUT
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

struct VS_IN
{
    float3 pos : POSITION;
    float2 uv : TEXCOORD0;
};

VS_OUT VSMain(VS_IN input)
{
    VS_OUT output;
    output.pos = mul(float4(input.pos, 1.0f), g_mvp);
    output.uv = input.uv;
    return output;
}

float4 PSMain(VS_OUT input) : SV_TARGET
{
    const float focus = g_color.x;
    const float start = g_color.y;
    const float full = max(1.0f, g_color.z);
    const float strength = saturate(g_color.w);

    float4 sharp = g_texColor.Sample(g_sampler, input.uv);
    float depth = g_texVelocity.Sample(g_sampler, input.uv).z;

    // ぼけの量(0: くっきり 〜 1: いちばんぼける)
    float coc = (depth <= 0.0f) ? 1.0f : saturate((depth - focus - start) / full);
    coc *= strength;

    // 少しぼける所は 1/2、強くぼける所は 1/4 の絵へ寄せる
    float3 half = g_texBlurHalf.Sample(g_sampler, input.uv).rgb;
    float3 quarter = g_texBlurQuarter.Sample(g_sampler, input.uv).rgb;
    float3 blurred = lerp(half, quarter, saturate(coc * 2.0f - 1.0f));
    float3 color = lerp(sharp.rgb, blurred, saturate(coc * 2.0f));
    return float4(color, 1.0f);
}
