// ライブのステージ照明(StageLightRender)のピクセルシェーダー。テクスチャは使わず、すべて手続きで描く。
// 光るもの(2〜5)は加算合成で描き、1.0 を超える明るさはブルームで光ってにじむ。
// メインの描き込み先は MRT(色＋速度)なので2つ出す。速度は出さない(モーションブラーの対象外)。

cbuffer StageLightGlobal : register(b0)
{
    float4x4 g_viewProj;
    float4   g_camPos;      // xyz: カメラの位置, w: 時間(秒)
    float4   g_camRight;
    float4   g_camUp;
    float4   g_mode;        // x: 描くもの
    float4   g_floorRect;   // 床の範囲 x0, z0, x1, z1
    float4   g_floorParams; // x: 床の高さ, y: 前の縁の光の幅, z: 光の輪の明るさ, w: もやの濃さ
    float4   g_colorA;
    float4   g_colorB;
    float4   g_wallRect;
    float4   g_wallParams;  // x: 奥行き(z), y: 明るさ, z: 流れる速さ, w: 1マスの大きさ
};

struct PSInput
{
    float4 pos      : SV_POSITION;
    float2 uv       : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
    float3 normal   : TEXCOORD2;
    float4 color    : TEXCOORD3;
    float4 extra    : TEXCOORD4;
};

struct PSOutput
{
    float4 color    : SV_TARGET0;
    float4 velocity : SV_TARGET1;
};

// もやの揺らぎ(なめらかな手続きの揺らぎ。0..1)
float Haze(float3 p, float t)
{
    float n = sin(p.x * 0.11f + t * 0.31f) * sin(p.y * 0.13f - t * 0.23f) * sin(p.z * 0.09f + t * 0.17f);
    n += 0.5f * sin(p.x * 0.27f - t * 0.41f + p.z * 0.19f) * sin(p.y * 0.23f + t * 0.29f);
    return saturate(0.5f + 0.5f * n / 1.5f);
}

PSOutput PSMain(PSInput pin)
{
    PSOutput o;
    o.velocity = float4(0.0f, 0.0f, 0.0f, 0.0f);
    const int mode = (int)g_mode.x;
    const float time = g_camPos.w;

    if (mode == 0)
    {
        // 背景: 上から下へのグラデーションに、周りを少し落とす。
        float3 c = lerp(g_colorA.rgb, g_colorB.rgb, pin.uv.y);
        float2 d = pin.uv - float2(0.5f, 0.55f);
        c *= saturate(1.15f - dot(d, d) * 1.6f);
        o.color = float4(c, 1.0f);
        return o;
    }

    if (mode == 1)
    {
        // 床: 暗い板に、うっすら継ぎ目。前の縁は光らせてステージの輪郭を見せる。
        float3 c = g_colorA.rgb;
        float2 panel = abs(frac(pin.worldPos.xz / 8.0f) - 0.5f);
        float seam = smoothstep(0.47f, 0.5f, max(panel.x, panel.y));
        c *= 1.0f - seam * 0.35f;
        float fromFront = pin.worldPos.z - g_floorRect.y;
        float edge = saturate(1.0f - fromFront / max(0.01f, g_floorParams.y));
        c += g_colorB.rgb * g_colorB.a * edge * edge;
        o.color = float4(c, 1.0f);
        return o;
    }

    if (mode == 2)
    {
        // 床の光の輪: 中心が明るく、外へなめらかに消える。
        float d = length(pin.uv * 2.0f - 1.0f);
        float fall = saturate(1.0f - d);
        fall = fall * fall * (3.0f - 2.0f * fall);
        float k = fall * pin.color.a * pin.extra.x * g_floorParams.z * 1.5f;
        o.color = float4(pin.color.rgb * k, k);
        return o;
    }

    if (mode == 3)
    {
        // ビーム: 正面から見ている所ほど濃く、縁(視線に平行な面)ほど薄くして、柔らかい光の柱にする。
        float3 N = normalize(pin.normal);
        float3 V = normalize(g_camPos.xyz - pin.worldPos);
        float facing = pow(abs(dot(N, V)), 1.3f);
        float along = pin.extra.x;
        float lengthFade = pow(saturate(1.0f - along), 1.7f) * smoothstep(0.0f, 0.04f, along);
        float core = exp(-along * 18.0f) * 0.8f;
        float haze = lerp(1.0f, Haze(pin.worldPos, time), g_floorParams.w);
        float k = pin.color.a * (facing * lengthFade * haze + core * facing) * 0.5f;
        o.color = float4(pin.color.rgb * k, k);
        return o;
    }

    if (mode == 6)
    {
        // レーザー: 白に近い細い芯と、色の付いた薄い光のにじみ。もやで少しまだらにする。
        float x = pin.extra.x;
        float along = pin.extra.y;
        float coreWidth = max(0.08f, pin.extra.z);
        float core = exp(-x * x / (coreWidth * coreWidth) * 2.0f);
        float glow = exp(-x * x * 4.0f) * 0.35f;
        float lengthFade = smoothstep(0.0f, 0.01f, along) * pow(saturate(1.0f - along), 0.6f);
        float haze = lerp(1.0f, 0.4f + 1.2f * Haze(pin.worldPos, time), g_floorParams.w);
        float k = pin.color.a * (core * 2.2f + glow) * lengthFade * haze;
        float3 c = lerp(pin.color.rgb, float3(1.0f, 1.0f, 1.0f), saturate(core * 0.35f));
        o.color = float4(c * k, k);
        return o;
    }

    if (mode == 7)
    {
        // 特効の粒。0: 紙吹雪, 1: 金テープ は縁のくっきりした四角、2: 火花(と光の滝)は先が明るく尾の消える帯、3: 雪は縁のぼけた丸。
        // 7: 地面を這うスモーク、8: 炎の粒、10: 三日月。
        float2 q = pin.uv * 2.0f - 1.0f;
        float shape;

        if (pin.extra.x > 9.5f)
        {
            // 三日月: 丸から、右上へずらした丸をくり抜く。縁は少しぼかし、まわりにうっすら光の暈。
            float disk = smoothstep(0.62f, 0.57f, length(q));
            float cut = smoothstep(0.57f, 0.52f, length(q - float2(0.26f, 0.14f)));
            float glow = exp(-dot(q, q) * 3.0f) * 0.12f;
            shape = disk * (1.0f - cut) * 1.4f + glow;
        }
        else if (pin.extra.x > 7.5f)
        {
            // 炎の粒: 芯が明るく、まわりへ柔らかく広がる丸(重なって炎の柱になる)。
            float r2 = dot(q, q);
            shape = (exp(-r2 * 6.0f) * 1.2f + exp(-r2 * 2.0f) * 0.3f) * saturate(1.0f - r2);
        }
        else if (pin.extra.x > 6.5f)
        {
            // 地面を這うスモーク: 芯の無い、とても柔らかい丸の上半分だけ(粒の中心は床の近く。下半分は床に刺さるので消す)。
            float r2 = dot(q, q);
            shape = exp(-r2 * 2.5f) * saturate(1.0f - r2) * smoothstep(0.45f, 0.8f, pin.uv.y);
        }
        else if (pin.extra.x > 5.5f)

        {
            // 瘴気のもや: 芯の無い、ふんわり広がる丸(重なってもやになる)。
            float r2 = dot(q, q);
            shape = exp(-r2 * 3.5f) * saturate(1.0f - r2);
        }
        else if (pin.extra.x > 4.5f)
        {
            // キラキラ: 細い十字の光と、明るい芯。
            float2 a = abs(q);
            float crossH = exp(-a.y * a.y * 900.0f) * exp(-a.x * 3.0f);
            float crossV = exp(-a.x * a.x * 900.0f) * exp(-a.y * 3.0f);
            float core = exp(-dot(q, q) * 40.0f) * 1.5f;
            shape = crossH + crossV + core;
        }
        else if (pin.extra.x > 3.5f)
        {
            // イルミネーションの電球: 芯が明るく(ブルームでにじむ)、周りがふんわり。
            float r2 = dot(q, q);
            shape = exp(-r2 * 9.0f) * 1.6f + exp(-r2 * 2.5f) * 0.25f;
        }
        else if (pin.extra.x > 2.5f)
        {
            shape = smoothstep(1.0f, 0.2f, length(q));
        }
        else if (pin.extra.x > 1.5f)
        {
            float across = exp(-q.x * q.x * 3.0f);
            float tail = pin.uv.y * pin.uv.y;   // uv.y=1 が先(粒の今の位置)
            shape = across * tail;
        }
        else
        {
            float2 e = abs(q);
            shape = smoothstep(1.0f, 0.8f, max(e.x, e.y));
        }
        float k = pin.color.a * shape;
        o.color = float4(pin.color.rgb * k, k);
        return o;
    }

    if (mode == 4)
    {
        // 灯体の光の玉: 芯はとても明るく(ブルームでにじむ)、周りはふんわり。芯は白へ寄せる。
        float2 q = pin.uv * 2.0f - 1.0f;
        float r2 = dot(q, q);
        float core = exp(-r2 * 22.0f) * 3.0f;
        float halo = exp(-r2 * 4.0f) * 0.5f;
        float facing = 0.25f + 0.75f * pin.extra.x * pin.extra.x;
        float k = (core + halo) * pin.color.a * facing;
        float3 c = lerp(pin.color.rgb, float3(1.0f, 1.0f, 1.0f), saturate(core * 0.25f));
        o.color = float4(c * k, k);
        return o;
    }

    // mode 5: LED ウォール。粒の並びに、色の波を流す。
    {
        float cell = max(0.1f, g_wallParams.w);
        float2 grid = pin.worldPos.xy / cell;
        float2 id = floor(grid);
        float2 local = frac(grid) - 0.5f;
        float dotMask = smoothstep(0.42f, 0.28f, length(local));
        float speed = g_wallParams.z;
        float wave = sin(id.x * 0.33f + time * speed) * sin(id.y * 0.21f - time * speed * 0.7f);
        float sweep = sin((id.x + id.y) * 0.12f - time * speed * 1.6f);
        float mixRate = saturate(0.5f + 0.5f * wave);
        float3 c = lerp(g_colorA.rgb, g_colorB.rgb, mixRate);
        float bright = g_wallParams.y * (0.25f + 0.75f * saturate(0.5f + 0.5f * sweep)) * dotMask;
        // 縁へ向かって少し暗くして、四角い板に見えすぎないようにする
        float2 e = abs(pin.worldPos.xy - float2((g_wallRect.x + g_wallRect.z) * 0.5f, (g_wallRect.y + g_wallRect.w) * 0.5f)) / (0.5f * abs(g_wallRect.zw - g_wallRect.xy));
        bright *= saturate(1.2f - max(e.x, e.y) * 0.4f);
        o.color = float4(c * bright, bright);
        return o;
    }
}
