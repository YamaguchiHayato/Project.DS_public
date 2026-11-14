// ライブのステージ照明(StageLightRender)の頂点シェーダー。
// 1つのシェーダーで、描くもの(g_mode.x)ごとに形を作り分ける。
//   0: 背景(画面いっぱい・いちばん奥)      1: 床(不透明)              2: 床に落ちる光の輪(ビームごと)
//   3: ビーム(円錐・ビームごと)            4: 灯体の光の玉(ビームごと) 5: 奥の LED ウォール
//   6: レーザー(細い帯・ビームごと)        7: 特効の粒(紙吹雪・金テープ・火花)
// ビーム・レーザー・光の輪・光の玉は、同じビームの一覧(g_beams)を SV_InstanceID で引いて作る。
// 円錐のビームとレーザーは params.w で分け、違う種類の描き方では潰す(画面の外へ出す)。
// 特効の粒は CPU で持たず、発生源(g_emitters)と時刻から、打ち出してからの経過で位置を求める。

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
    float4 params;        // x: 根元の太さ, y: 光の玉の大きさ, z: 光の輪の明るさの倍率, w: 種類(0: 円錐, 1: レーザー)
};
StructuredBuffer<Beam> g_beams : register(t0);

// 特効の発生源1つぶん(C++ の StageLightRender::Emitter と同じ並び)
struct Emitter
{
    float3 position;      // 発生源の中心
    float  startTime;     // 始まる時刻(秒)
    float3 extent;        // 発生源の広がり(半分の大きさ)
    float  duration;      // 出し続ける秒数(紙吹雪は打ち出す時間の幅)
    float4 colorA;        // rgb: 色1, a: 明るさ
    float4 colorB;        // rgb: 色2, a: 乱数の種
    float4 params;        // x: 種類(0: 紙吹雪, 1: 金テープ, 2: 火花), y: 粒の数, z: 打ち出す速さ, w: 粒の大きさ
    float4 launch;        // xyz: 打ち出す向き, w: 向きのばらつき
};
StructuredBuffer<Emitter> g_emitters : register(t1);

static const uint PARTICLES_PER_EMITTER = 1024;   // C++ の StageLightRender::PARTICLES_PER_EMITTER と同じにすること

/* 紙吹雪・金テープの動き。打ち出してから空気抵抗で減速し、落ちる速さ(終端速度)に近づく。*/
static const float CONFETTI_DRAG = 1.7f;          // 紙吹雪の空気抵抗(大きいほどすぐ止まる)
static const float TAPE_DRAG = 1.1f;              // 金テープの空気抵抗
static const float CONFETTI_FALL = 3.2f;          // 紙吹雪の落ちる速さ
static const float TAPE_FALL = 4.5f;              // 金テープの落ちる速さ
static const float CONFETTI_SWAY = 1.6f;          // ひらひら揺れる幅
static const float CONFETTI_FADE_START = 16.0f;   // 打ち出してから消え始めるまでの秒数(床に積もったものも消す)
static const float CONFETTI_FADE_TIME = 4.0f;     // 消えきるまでの秒数

/* 火花の動き。*/
static const float SPARK_LIFE = 1.5f;             // 火花1粒の寿命(秒)
static const float SPARK_GRAVITY = 70.0f;         // 重力
static const float SPARK_STREAK = 0.035f;         // 速さに対する尾の長さ

/* レーザーの太さ。遠くても画面上で数ピクセルの太さを保つ(細すぎるとちらついて消える)。*/
static const float LASER_PIXEL_RATE = 0.0045f;    // カメラからの距離に対する帯の幅

// 整数の乱数(PCG)
uint PcgHash(uint v)
{
    uint state = v * 747796405u + 2891336453u;
    uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}

// 粒ごと・用途ごとの 0..1 の乱数
float Rand(uint seed, uint particle, uint key)
{
    return (float)PcgHash(seed ^ PcgHash(particle * 16u + key)) / 4294967295.0f;
}

// 軸 axis まわりに angle 回す(ロドリゲスの回転公式)
float3 RotateAxis(float3 v, float3 axis, float angle)
{
    float c = cos(angle);
    float s = sin(angle);
    return v * c + cross(axis, v) * s + axis * dot(axis, v) * (1.0f - c);
}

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

    // 画面の外へ出して描かない形
    const float4 hidden = float4(0.0f, 0.0f, -1.0f, 1.0f);

    if (mode == 7)
    {
        // 特効の粒。インスタンスの番号を、発生源と、その中の粒の番号に分ける。
        uint emitterIndex = vin.instId / PARTICLES_PER_EMITTER;
        uint particle = vin.instId % PARTICLES_PER_EMITTER;
        Emitter em = g_emitters[emitterIndex];
        if ((float)particle >= em.params.y)
        {
            o.pos = hidden;
            return o;
        }

        const int kind = (int)(em.params.x + 0.5f);
        const uint seed = (uint)em.colorB.a + emitterIndex * 7919u;
        const float elapsed = g_camPos.w - em.startTime;
        const float floorY = g_floorParams.x + 0.03f;
        float3 p;
        float3 axisA;   // 四角形の横
        float3 axisB;   // 四角形の縦
        float3 color;
        float bright;

        if (kind == 2)
        {
            // 火花: 出し続ける。粒ごとに寿命の中で時刻をずらし、寿命ごとに生まれ直す(生まれ直すたびに向きを変える)。
            float offset = ((float)particle / max(1.0f, em.params.y)) * SPARK_LIFE;
            float cycle = floor((elapsed - offset) / SPARK_LIFE);
            float born = offset + cycle * SPARK_LIFE;
            float age = elapsed - born;
            if (born < 0.0f || born > em.duration)
            {
                o.pos = hidden;
                return o;
            }
            uint key = particle + (uint)(cycle + 4096.0f) * PARTICLES_PER_EMITTER;
            float3 start = em.position + (float3(Rand(seed, key, 0u), 0.0f, Rand(seed, key, 1u)) * 2.0f - 1.0f) * em.extent;
            float3 spread = float3(Rand(seed, key, 2u) * 2.0f - 1.0f, 0.0f, Rand(seed, key, 3u) * 2.0f - 1.0f) * em.launch.w;
            float3 v0 = normalize(em.launch.xyz + spread) * em.params.z * (0.7f + 0.3f * Rand(seed, key, 4u));
            p = start + v0 * age + float3(0.0f, -0.5f * SPARK_GRAVITY * age * age, 0.0f);
            float3 velocity = v0 + float3(0.0f, -SPARK_GRAVITY * age, 0.0f);
            if (p.y < floorY || age > SPARK_LIFE)
            {
                o.pos = hidden;
                return o;
            }

            // 速さの向きに伸ばした帯にする(尾を引く)。
            float speed = length(velocity);
            axisB = velocity / max(1.0e-3f, speed);
            float3 toCam = g_camPos.xyz - p;
            axisA = cross(axisB, toCam);
            axisA = (dot(axisA, axisA) > 1.0e-6f) ? normalize(axisA) : g_camRight.xyz;
            float streak = max(em.params.w * 2.0f, speed * SPARK_STREAK);
            float2 local = float2(vin.localPos.x * em.params.w, (vin.localPos.y - 1.0f) * streak);
            p += axisA * local.x + axisB * local.y;

            // 熱いうちは白っぽく、冷めると色2(橙)へ。寿命の終わりへ暗くし、ちらつかせる。
            float heat = saturate(1.0f - age / SPARK_LIFE);
            color = lerp(em.colorB.rgb, em.colorA.rgb, heat * heat);
            bright = em.colorA.a * heat * (0.7f + 0.3f * sin(age * 60.0f + (float)particle));
            o.extra = float4(2.0f, 0.0f, 0.0f, 0.0f);
        }
        else
        {
            // 紙吹雪・金テープ: 打ち出す時間の幅の中でばらばらに飛び出す。
            float launchTime = Rand(seed, particle, 0u) * em.duration;
            float age = elapsed - launchTime;
            if (age < 0.0f || age > CONFETTI_FADE_START + CONFETTI_FADE_TIME)
            {
                o.pos = hidden;
                return o;
            }

            bool isTape = kind == 1;
            float drag = isTape ? TAPE_DRAG : CONFETTI_DRAG;
            float3 terminal = float3(0.0f, isTape ? -TAPE_FALL : -CONFETTI_FALL, 0.0f);
            float3 start = em.position + (float3(Rand(seed, particle, 1u), Rand(seed, particle, 2u), Rand(seed, particle, 3u)) * 2.0f - 1.0f) * em.extent;
            float3 spread = float3(Rand(seed, particle, 4u) * 2.0f - 1.0f, 0.0f, Rand(seed, particle, 5u) * 2.0f - 1.0f) * em.launch.w;
            float3 v0 = normalize(em.launch.xyz + spread) * em.params.z * (0.55f + 0.45f * Rand(seed, particle, 6u));

            // 空気抵抗のある放物線: 速さは v0 から終端速度へ指数で近づく。
            float decay = 1.0f - exp(-drag * age);
            p = start + (v0 - terminal) / drag * decay + terminal * age;
            float swayPhase = Rand(seed, particle, 7u) * 6.2831853f;
            float swaySpeed = 1.5f + 1.5f * Rand(seed, particle, 8u);
            p.x += sin(age * swaySpeed + swayPhase) * CONFETTI_SWAY * decay;
            p.z += cos(age * swaySpeed * 0.8f + swayPhase) * CONFETTI_SWAY * decay;

            // くるくる回る。床に着いたら平らに寝かせる。
            float3 axis = normalize(float3(Rand(seed, particle, 9u), Rand(seed, particle, 10u), Rand(seed, particle, 11u)) * 2.0f - 1.0f + 1.0e-3f);
            float spin = (isTape ? 3.0f : 6.0f) + 6.0f * Rand(seed, particle, 12u);
            float angle = age * spin + swayPhase;
            axisA = RotateAxis(float3(1.0f, 0.0f, 0.0f), axis, angle);
            axisB = RotateAxis(float3(0.0f, 0.0f, 1.0f), axis, angle);
            if (p.y <= floorY)
            {
                p.y = floorY;
                axisA = float3(cos(swayPhase), 0.0f, sin(swayPhase));
                axisB = float3(-axisA.z, 0.0f, axisA.x);
            }
            float3 normal = cross(axisA, axisB);

            // 金テープは細長く、紙吹雪は小さな四角。
            float2 size = isTape ? float2(em.params.w * 0.45f, em.params.w * 5.0f) : float2(em.params.w, em.params.w * 0.65f);
            float2 local = float2(vin.localPos.x, vin.localPos.y - 0.5f) * size;
            p += axisA * local.x + axisB * local.y;

            // 2色からどちらか。カメラへ面が向いた瞬間にきらっと光る。
            color = (Rand(seed, particle, 13u) < 0.5f) ? em.colorA.rgb : em.colorB.rgb;
            float3 toCam = normalize(g_camPos.xyz - p);
            float facing = abs(dot(normal, toCam));
            float glint = pow(facing, 16.0f) * 2.5f;
            float fade = saturate(1.0f - (age - CONFETTI_FADE_START) / CONFETTI_FADE_TIME);
            bright = em.colorA.a * (0.18f + 0.25f * facing + glint) * fade;
            o.extra = float4(isTape ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f);
        }

        o.worldPos = p;
        o.pos = mul(float4(p, 1.0f), g_viewProj);
        o.color = float4(color, bright);
        return o;
    }

    Beam beam = g_beams[vin.instId];
    o.color = beam.color;
    const bool isLaser = beam.params.w > 0.5f;

    // 円錐の描き方(光の輪・ビーム)ではレーザーを、レーザーの描き方では円錐のビームを潰す。
    if (((mode == 2 || mode == 3) && isLaser) || (mode == 6 && !isLaser))
    {
        o.pos = hidden;
        return o;
    }

    if (mode == 6)
    {
        // レーザー: 灯体から先へ伸びる細い帯。いつもカメラへ面を向け、遠くても数ピクセルの太さを保つ。
        float along = vin.localPos.y * beam.length;
        float3 p = beam.origin + beam.direction * along;
        float3 toCam = g_camPos.xyz - p;
        float distance = length(toCam);
        float3 side = cross(beam.direction, toCam);
        side = (dot(side, side) > 1.0e-6f) ? normalize(side) : g_camRight.xyz;
        float width = max(beam.params.x, distance * LASER_PIXEL_RATE);
        p += side * vin.localPos.x * width;
        o.worldPos = p;
        o.pos = mul(float4(p, 1.0f), g_viewProj);
        // x: 帯の横(-1..1), y: 根元からの割合, z: 帯の幅に対する芯の太さ
        o.extra = float4(vin.localPos.x * 2.0f, vin.localPos.y, saturate(beam.params.x / width), 0.0f);
        return o;
    }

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
