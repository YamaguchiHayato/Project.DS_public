// ライブのステージ照明(StageLightRender)の頂点シェーダー。
// 1つのシェーダーで、描くもの(g_mode.x)ごとに形を作り分ける。
//   0: 背景(画面いっぱい・いちばん奥)      1: 床(不透明)              2: 床に落ちる光の輪(ビームごと)
//   3: ビーム(円錐・ビームごと)            4: 灯体の光の玉(ビームごと) 5: 奥の LED ウォール
// ビーム・光の輪・光の玉は、同じビームの一覧(g_beams)を SV_InstanceID で引いて作る。

cbuffer StageLightGlobal : register(b0)
{
    float4x4 g_viewProj;    // ビュー射影(転置済み)
    float4   g_camPos;      // xyz: カメラの位置, w: 時間(秒)
    float4   g_camRight;    // xyz: カメラの右(ビルボード用)
    float4   g_camUp;       // xyz: カメラの上(ビルボード用)
    float4   g_mode;        // x: 描くもの
    float4   g_floorRect;   // 床の範囲 x0, z0, x1, z1
    float4   g_floorParams; // x: 床の高さ, y: 前の縁の光の幅, z: 光の輪の明るさ, w: もやの濃さ
    float4   g_colorA;      // 背景の上 / 床の色 / LED の色1
    float4   g_colorB;      // 背景の下 / 前の縁の色 / LED の色2
    float4   g_wallRect;    // LED ウォールの範囲 x0, y0, x1, y1
    float4   g_wallParams;  // x: 奥行き(z), y: 明るさ, z: 流れる速さ, w: 1マスの大きさ
};

// ビーム1本ぶん(C++ の StageLightRender::Beam と同じ並び)
struct Beam
{
    float3 origin;        // 灯体の位置
    float  length;        // ビームの長さ
    float3 direction;     // 向き(長さ1)
    float  tanHalfAngle;  // 広がり(半角の tan)
    float4 color;         // rgb: 色, a: 明るさ
    float4 params;        // x: 根元の太さ, y: 光の玉の大きさ, z: 光の輪の明るさの倍率, w: 未使用
};
StructuredBuffer<Beam> g_beams : register(t0);

struct VSInput
{
    float2 localPos : POSITION;  // 四角形: x -0.5..0.5, y 0..1 / 円錐: x 周の位置 0..1, y 根元→先 0..1
    float2 uv       : TEXCOORD0;
    uint   instId   : SV_InstanceID;
};

struct VSOutput
{
    float4 pos      : SV_POSITION;
    float2 uv       : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
    float3 normal   : TEXCOORD2;
    float4 color    : TEXCOORD3;
    float4 extra    : TEXCOORD4;
};

static const float PI2 = 6.28318530f;

// v に直交する2本の軸
void MakeBasis(float3 v, out float3 a, out float3 b)
{
    float3 up = abs(v.y) < 0.99f ? float3(0.0f, 1.0f, 0.0f) : float3(1.0f, 0.0f, 0.0f);
    a = normalize(cross(up, v));
    b = cross(v, a);
}

VSOutput VSMain(VSInput vin)
{
    VSOutput o = (VSOutput)0;
    const int mode = (int)g_mode.x;
    o.uv = vin.uv;

    if (mode == 0)
    {
        // 背景: 画面いっぱい、深度はいちばん奥(1.0)。何も描かれていない所にだけ出る。
        float2 ndc = float2(vin.localPos.x * 2.0f, vin.localPos.y * 2.0f - 1.0f);
        o.pos = float4(ndc, 1.0f, 1.0f);
        o.uv = float2(vin.uv.x, 1.0f - vin.uv.y);
        return o;
    }

    if (mode == 1)
    {
        // 床: 範囲いっぱいの水平な四角形。
        float3 p = float3(lerp(g_floorRect.x, g_floorRect.z, vin.localPos.x + 0.5f), g_floorParams.x, lerp(g_floorRect.y, g_floorRect.w, vin.localPos.y));
        o.worldPos = p;
        o.pos = mul(float4(p, 1.0f), g_viewProj);
        return o;
    }

    if (mode == 5)
    {
        // LED ウォール: 奥に立てた四角形。
        float3 p = float3(lerp(g_wallRect.x, g_wallRect.z, vin.localPos.x + 0.5f), lerp(g_wallRect.y, g_wallRect.w, vin.localPos.y), g_wallParams.x);
        o.worldPos = p;
        o.pos = mul(float4(p, 1.0f), g_viewProj);
        return o;
    }

    Beam beam = g_beams[vin.instId];
    o.color = beam.color;

    if (mode == 2)
    {
        // 床の光の輪: ビームの中心線が床と交わる所に、ビームの太さの円を置く。床へ向かっていなければ潰す。
        float floorY = g_floorParams.x + 0.05f;
        float dy = beam.direction.y;
        float t = (dy < -0.05f) ? (floorY - beam.origin.y) / dy : -1.0f;
        if (t <= 0.0f || t > beam.length)
        {
            o.pos = float4(0.0f, 0.0f, -1.0f, 1.0f);
            return o;
        }
        float3 hit = beam.origin + beam.direction * t;
        float radius = beam.params.x + beam.tanHalfAngle * t;
        // 斜めに当たるほど前後に伸びる(楕円)。伸びる向きはビームの水平成分。
        float2 flat = beam.direction.xz;
        float flatLen = length(flat);
        float2 along = flatLen > 1.0e-4f ? flat / flatLen : float2(0.0f, 1.0f);
        float2 side = float2(-along.y, along.x);
        float stretch = 1.0f / max(0.25f, abs(dy));
        float2 local = float2(vin.localPos.x, vin.localPos.y - 0.5f) * 2.0f * radius;
        float2 xz = hit.xz + side * local.x + along * local.y * stretch;
        o.worldPos = float3(xz.x, floorY, xz.y);
        o.pos = mul(float4(o.worldPos, 1.0f), g_viewProj);
        // 遠いほど光は広がって弱まる
        o.extra = float4(beam.params.z / (1.0f + t * 0.01f), 0.0f, 0.0f, 0.0f);
        return o;
    }

    if (mode == 3)
    {
        // ビーム: 根元から先へ広がる円錐。周の位置と根元からの割合で頂点を置く。
        float3 a, b;
        MakeBasis(beam.direction, a, b);
        float angle = vin.localPos.x * PI2;
        float along = vin.localPos.y * beam.length;
        float radius = beam.params.x + beam.tanHalfAngle * along;
        float3 radial = a * cos(angle) + b * sin(angle);
        float3 p = beam.origin + beam.direction * along + radial * radius;
        o.worldPos = p;
        o.normal = radial;
        o.pos = mul(float4(p, 1.0f), g_viewProj);
        o.extra = float4(vin.localPos.y, beam.length, 0.0f, 0.0f);
        return o;
    }

    // mode 4: 灯体の光の玉。カメラに正対する四角形。
    {
        float size = beam.params.y;
        float2 local = float2(vin.localPos.x, vin.localPos.y - 0.5f) * size;
        float3 p = beam.origin + g_camRight.xyz * local.x + g_camUp.xyz * local.y;
        // カメラの方を向いているほど明るい(背中から見た灯体は暗く見える)
        float3 toCam = normalize(g_camPos.xyz - beam.origin);
        float facing = saturate(dot(toCam, beam.direction) * 0.5f + 0.5f);
        o.worldPos = p;
        o.pos = mul(float4(p, 1.0f), g_viewProj);
        o.extra = float4(facing, 0.0f, 0.0f, 0.0f);
        return o;
    }
}
