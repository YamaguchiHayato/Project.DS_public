// ライブのステージ照明(StageLightRender)の頂点シェーダー。
// 1つのシェーダーで、描くもの(g_mode.x)ごとに形を作り分ける。
//   0: 背景(画面いっぱい・いちばん奥)      1: 床(不透明)              2: 床に落ちる光の輪(ビームごと)
//   3: ビーム(円錐・ビームごと)            4: 灯体の光の玉(ビームごと) 5: 奥の LED ウォール
//   6: レーザー(細い帯・ビームごと)        7: 特効の粒(紙吹雪・金テープ・火花・雪)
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
    float4 params;        // x: 種類(0: 紙吹雪, 1: 金テープ, 2: 火花, 3: 雪, 4: イルミネーションの木, 5: キラキラ), y: 粒の数, z: 打ち出す速さ(雪は落ちる速さ), w: 粒の大きさ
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

/* 雪の動き。*/
static const float SNOW_SWAY = 0.8f;              // ふわふわ横に揺れる幅
static const float SNOW_NEAR_HIDE = 3.0f;         // カメラからこれより近い粒は出さない
static const float SNOW_NEAR_FULL = 12.0f;        // カメラからこれより遠い粒はそのままの明るさ(間は近いほど薄く)

/* イルミネーションの木。*/
static const float TREE_FADE = 0.3f;              // 点く時・消える時にかける秒数

/* キラキラ。*/
static const float GLITTER_LIFE = 2.2f;           // 1粒が現れてから消えるまでの秒数(粒ごとに 0.7〜1.3 倍)

/* 瘴気のもや。*/
static const float SMOKE_LIFE = 1.4f;             // 1粒が湧いてから消えるまでの秒数(粒ごとに 0.7〜1.3 倍)
static const float SMOKE_SWAY = 2.5f;             // 立ちのぼりながら横へゆらぐ幅(上ほど大きく揺れる)
static const float SMOKE_GROW = 2.2f;             // 消えるまでに大きくなる倍率(湧いた時の大きさに足す)


/* 地面を這うスモーク。*/
static const float FOG_LIFE = 7.0f;               // 1粒が現れてから消えるまでの秒数(粒ごとに 0.7〜1.3 倍)
static const float FOG_SWAY = 1.5f;               // ゆらぐ幅
static const float FOG_GROW = 0.6f;               // 消えるまでに大きくなる倍率
static const float FOG_NEAR_HIDE = 2.0f;          // カメラからこれより近い粒は出さない(目の前が真っ白になるのを防ぐ)
static const float FOG_NEAR_FULL = 14.0f;         // カメラからこれより遠い粒はそのままの濃さ

/* 炎の柱。*/
static const float FLAME_LIFE = 0.55f;            // 炎の粒1つの寿命(秒。粒ごとに 0.7〜1.3 倍)
static const float FLAME_SWAY = 1.2f;             // 立ちのぼりながら揺れる幅
static const float FLAME_SHRINK = 0.6f;           // 消えるまでに細くなる割合

/* 光の滝。*/
static const float FALL_STREAK = 0.2f;            // 落ちる速さに対する尾の長さ

/* 三日月。*/
static const float MOON_FADE = 0.5f;              // 出る時・消える時にかける秒数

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


        if (kind == 10)
        {
            // 三日月: position にカメラを向く板を1枚置き、ピクセルシェーダーで三日月の形に抜く。startTime から duration の間出す。
            if (particle != 0u || elapsed < 0.0f || elapsed > em.duration + MOON_FADE)
            {
                o.pos = hidden;
                return o;
            }
            p = em.position;
            axisA = g_camRight.xyz;
            axisB = g_camUp.xyz;
            float2 quad = float2(vin.localPos.x, vin.localPos.y - 0.5f) * em.params.w;
            p += axisA * quad.x + axisB * quad.y;
            float fade = saturate(elapsed / MOON_FADE) * saturate((em.duration - elapsed) / MOON_FADE + 1.0f);
            color = em.colorA.rgb;
            bright = em.colorA.a * fade;
            o.extra = float4(10.0f, 0.0f, 0.0f, 0.0f);
        }
        else if (kind == 9)
        {
            // 光の滝: extent の箱の上から真下へ、尾を引く光の粒が流れ落ち続ける(雪と同じく、始まった時にはもう流れている)。
            // 底(か床)まで落ちたら上へ戻り、戻るたびに横の位置を変える。duration を過ぎてから上に戻った粒は出さない。
            float height = max(1.0f, em.extent.y * 2.0f);
            float fallSpeed = max(0.1f, em.params.z) * (0.8f + 0.4f * Rand(seed, particle, 1u));
            float period = height / fallSpeed;
            float phase = Rand(seed, particle, 0u) * period;
            float run = elapsed + phase;
            float cycle = floor(run / period);
            float local = run / period - cycle;            // 0: 箱の上 → 1: 箱の底
            float born = cycle * period - phase;
            if (elapsed < 0.0f || born > em.duration)
            {
                o.pos = hidden;
                return o;
            }
            uint key = particle + (uint)(cycle + 4096.0f) * PARTICLES_PER_EMITTER;
            float3 top = em.position + float3((Rand(seed, key, 2u) * 2.0f - 1.0f) * em.extent.x, em.extent.y, (Rand(seed, key, 3u) * 2.0f - 1.0f) * em.extent.z);
            p = top + float3(0.0f, -height * local, 0.0f);
            if (p.y < floorY)
            {
                o.pos = hidden;
                return o;
            }

            // 真下へ伸ばした帯(上へ尾を引く)。
            axisB = float3(0.0f, -1.0f, 0.0f);
            float3 toCam = g_camPos.xyz - p;
            axisA = cross(axisB, toCam);
            axisA = (dot(axisA, axisA) > 1.0e-6f) ? normalize(axisA) : g_camRight.xyz;
            float streak = max(em.params.w * 4.0f, fallSpeed * FALL_STREAK);
            float2 quadF = float2(vin.localPos.x * em.params.w, (vin.localPos.y - 1.0f) * streak);
            p += axisA * quadF.x + axisB * quadF.y;

            // 箱の上と床の近くでは薄くする。粒ごとに細かく瞬かせる。
            float edgeFade = saturate(local * 6.0f) * saturate((p.y - floorY) / 3.0f);
            float twinkle = 0.7f + 0.3f * sin(g_camPos.w * (6.0f + 8.0f * Rand(seed, key, 4u)) + Rand(seed, key, 5u) * PI2);
            color = (Rand(seed, key, 6u) < 0.6f) ? em.colorA.rgb : em.colorB.rgb;
            bright = em.colorA.a * edgeFade * twinkle;
            o.extra = float4(2.0f, 0.0f, 0.0f, 0.0f);   // 形は火花と同じ(尾を引く帯)
        }
        else if (kind == 8)
        {
            // 炎の柱: extent の床から、炎の粒が勢いよく立ちのぼり、揺れて細くなりながら消える。消えるたびに根元から湧き直す。
            // params.z は立ちのぼる速さ。duration を過ぎてから湧く粒は出さない(今出ている粒は消えきる)。
            float life = FLAME_LIFE * (0.7f + 0.6f * Rand(seed, particle, 0u));
            float phase = Rand(seed, particle, 1u) * life;
            float run = elapsed + phase;
            float cycle = floor(run / life);
            float age = run - cycle * life;
            float born = cycle * life - phase;
            if (elapsed < 0.0f || born < 0.0f || born > em.duration)
            {
                o.pos = hidden;
                return o;
            }
            uint key = particle + (uint)(cycle + 4096.0f) * PARTICLES_PER_EMITTER;
            float t = age / life;
            float3 start = em.position + (float3(Rand(seed, key, 2u), 0.0f, Rand(seed, key, 3u)) * 2.0f - 1.0f) * em.extent;
            float swayPhase = Rand(seed, key, 4u) * PI2;
            float rise = em.params.z * age * (0.8f + 0.4f * Rand(seed, key, 5u));
            p = start + float3(sin(age * 9.0f + swayPhase) * FLAME_SWAY * t, rise, cos(age * 7.0f + swayPhase) * FLAME_SWAY * 0.7f * t);

            axisA = g_camRight.xyz;
            axisB = g_camUp.xyz;
            float size = em.params.w * (0.7f + 0.5f * Rand(seed, key, 6u)) * (1.0f - FLAME_SHRINK * t);
            float2 quadL = float2(vin.localPos.x, vin.localPos.y - 0.5f) * size;
            p += axisA * quadL.x + axisB * quadL.y;

            // 根元は白に近い黄色(色1)、上へ行くほど赤い橙(色2)。湧く時はすっと明るく、上で消える。ちらつかせる。
            float heat = 1.0f - t;
            color = lerp(em.colorB.rgb, em.colorA.rgb, heat * heat);
            float flicker = 0.75f + 0.25f * sin(g_camPos.w * 30.0f + (float)particle);
            bright = em.colorA.a * smoothstep(0.0f, 0.08f, t) * pow(saturate(heat), 1.3f) * flicker;
            o.extra = float4(8.0f, 0.0f, 0.0f, 0.0f);
        }
        else if (kind == 7)
        {
            // 地面を這うスモーク: extent の箱の中に大きな柔らかい粒を散らし、launch の向きへゆっくり流しながら入れ替える。
            // 粒の中心は床の近くに置き、ピクセルシェーダーで下半分を消す(床に刺さった切れ目を見せない)。
            // 始まった時にはもう立ち込めている。duration を過ぎてから現れる粒は出さない(今ある粒は消えきる)。
            float life = FOG_LIFE * (0.7f + 0.6f * Rand(seed, particle, 0u));
            float phase = Rand(seed, particle, 1u) * life;
            float run = elapsed + phase;
            float cycle = floor(run / life);
            float age = run - cycle * life;
            float born = cycle * life - phase;
            if (elapsed < 0.0f || born > em.duration)
            {
                o.pos = hidden;
                return o;
            }
            uint key = particle + (uint)(cycle + 4096.0f) * PARTICLES_PER_EMITTER;
            float t = age / life;
            float3 start = em.position + (float3(Rand(seed, key, 2u), Rand(seed, key, 3u), Rand(seed, key, 4u)) * 2.0f - 1.0f) * em.extent;
            float swayPhase = Rand(seed, key, 5u) * PI2;
            p = start + em.launch.xyz * em.params.z * age + float3(sin(age * 0.4f + swayPhase) * FOG_SWAY, 0.0f, cos(age * 0.3f + swayPhase) * FOG_SWAY);

            axisA = g_camRight.xyz;
            axisB = g_camUp.xyz;
            float size = em.params.w * (0.7f + 0.6f * Rand(seed, key, 6u)) * (1.0f + FOG_GROW * t);
            float2 quadG = float2(vin.localPos.x, vin.localPos.y - 0.5f) * size;
            float3 center = p;
            p += axisA * quadG.x + axisB * quadG.y;

            // ゆっくり濃くなって、ゆっくり薄れる。カメラのすぐそばの粒は薄くする。
            float camDistance = length(g_camPos.xyz - center);
            float nearFade = smoothstep(FOG_NEAR_HIDE, FOG_NEAR_FULL, camDistance);
            float envelope = smoothstep(0.0f, 0.25f, t) * smoothstep(1.0f, 0.6f, t);
            color = lerp(em.colorA.rgb, em.colorB.rgb, Rand(seed, key, 7u));
            bright = em.colorA.a * envelope * nearFade;
            o.extra = float4(7.0f, 0.0f, 0.0f, 0.0f);
        }
        else if (kind == 6)

        {
            // 瘴気のもや: extent の箱の中から湧いて、ゆらゆら立ちのぼりながら広がって薄れ、消えるたびに湧き直す柔らかい粒。
            // params.z は立ちのぼる速さ。duration を過ぎてから湧く粒は出さない(今出ている粒は消えきる)。
            // position を毎フレーム動かすと(銃に付けるなど)、もや全体が一緒に動く。
            float life = SMOKE_LIFE * (0.7f + 0.6f * Rand(seed, particle, 0u));
            float phase = Rand(seed, particle, 1u) * life;
            float run = elapsed + phase;
            float cycle = floor(run / life);
            float age = run - cycle * life;
            float born = cycle * life - phase;
            if (elapsed < 0.0f || born < 0.0f || born > em.duration)
            {
                o.pos = hidden;
                return o;
            }
            uint key = particle + (uint)(cycle + 4096.0f) * PARTICLES_PER_EMITTER;
            float t = age / life;
            float3 start = em.position + (float3(Rand(seed, key, 2u), Rand(seed, key, 3u), Rand(seed, key, 4u)) * 2.0f - 1.0f) * em.extent;
            float swayPhase = Rand(seed, key, 5u) * PI2;
            float swaySpeed = 1.2f + 1.2f * Rand(seed, key, 6u);
            p = start + float3(sin(age * swaySpeed + swayPhase) * SMOKE_SWAY * t, age * em.params.z, cos(age * swaySpeed * 0.8f + swayPhase) * SMOKE_SWAY * 0.7f * t);

            // いつもカメラへ向く。上へ行くほど広がる。
            axisA = g_camRight.xyz;
            axisB = g_camUp.xyz;
            float size = em.params.w * (0.6f + 0.6f * Rand(seed, key, 7u)) * (1.0f + SMOKE_GROW * t);
            float2 quad = float2(vin.localPos.x, vin.localPos.y - 0.5f) * size;
            p += axisA * quad.x + axisB * quad.y;

            // 湧く時はすっと濃くなり、立ちのぼるにつれて薄れる。色は2色を粒ごとに混ぜる。
            float envelope = smoothstep(0.0f, 0.15f, t) * pow(saturate(1.0f - t), 1.5f);
            color = lerp(em.colorA.rgb, em.colorB.rgb, Rand(seed, key, 8u));
            bright = em.colorA.a * envelope;
            o.extra = float4(6.0f, 0.0f, 0.0f, 0.0f);
        }
        else if (kind == 5)
        {
            // キラキラ: extent の箱の中に、ふっと現れて、ゆっくり漂いながら瞬いて消える粒。消えるたびに別の場所に現れる。
            // params.z は漂う速さ(上へ)。duration を過ぎてから現れる粒は出さない(今出ている粒は消えきる)。
            float life = GLITTER_LIFE * (0.7f + 0.6f * Rand(seed, particle, 0u));
            float phase = Rand(seed, particle, 1u) * life;
            float run = elapsed + phase;
            float cycle = floor(run / life);
            float age = run - cycle * life;
            float born = cycle * life - phase;
            if (elapsed < 0.0f || born < 0.0f || born > em.duration)
            {
                o.pos = hidden;
                return o;
            }
            uint key = particle + (uint)(cycle + 4096.0f) * PARTICLES_PER_EMITTER;
            float3 start = em.position + (float3(Rand(seed, key, 2u), Rand(seed, key, 3u), Rand(seed, key, 4u)) * 2.0f - 1.0f) * em.extent;
            float swayPhase = Rand(seed, key, 5u) * PI2;
            p = start + float3(sin(age * 0.9f + swayPhase) * 0.4f, age * em.params.z, cos(age * 0.7f + swayPhase) * 0.3f);

            // いつもカメラへ向く。大きさは粒ごとに少し変える。
            axisA = g_camRight.xyz;
            axisB = g_camUp.xyz;
            float size = em.params.w * (0.6f + 0.8f * Rand(seed, key, 6u));
            float2 quad = float2(vin.localPos.x, vin.localPos.y - 0.5f) * size;
            p += axisA * quad.x + axisB * quad.y;

            // 現れて消えるまでの山なりの明るさに、細かい瞬きを重ねる。
            float t = age / life;
            float envelope = sin(t * 3.14159265f);
            float twinkle = 0.55f + 0.45f * sin(g_camPos.w * (8.0f + 10.0f * Rand(seed, key, 7u)) + swayPhase);
            color = (Rand(seed, key, 8u) < 0.6f) ? em.colorA.rgb : em.colorB.rgb;
            bright = em.colorA.a * envelope * envelope * twinkle;
            o.extra = float4(5.0f, 0.0f, 0.0f, 0.0f);
        }
        else if (kind == 4)
        {
            // イルミネーションの木: 動かない光の粒を木の形に並べる。position が根元、extent.x が枝の広がり(半径)、
            // extent.y が高さ、extent.z が形(0: 枝を広げた落葉樹に電球を巻いたもの, 1: 円錐のクリスマスツリー)。
            // startTime から duration の間だけ灯り、点く時・消える時は短くフェードする。粒ごとにちらちら瞬く。
            if (elapsed < 0.0f || elapsed > em.duration + TREE_FADE)
            {
                o.pos = hidden;
                return o;
            }
            float radius = em.extent.x;
            float height = em.extent.y;
            float3 local3;
            if (em.extent.z > 0.5f)
            {
                // 円錐: 下ほど広い。面に散らす(下ほど多く)。
                float h = 1.0f - sqrt(Rand(seed, particle, 1u));
                float angle = Rand(seed, particle, 2u) * PI2;
                float r = radius * (1.0f - h) * (0.85f + 0.15f * Rand(seed, particle, 3u));
                local3 = float3(cos(angle) * r, h * height, sin(angle) * r);
            }
            else
            {
                // 落葉樹: 幹と、幹の上の方から斜め上へ伸びる枝に、電球を巻いたように並べる。
                const uint branchCount = 14u;
                uint branch = (uint)(Rand(seed, particle, 1u) * (float)(branchCount + 2u));
                float s = Rand(seed, particle, 2u);
                if (branch >= branchCount)
                {
                    // 幹
                    local3 = float3(0.0f, s * height * 0.45f, 0.0f);
                }
                else
                {
                    float baseY = height * (0.3f + 0.25f * Rand(seed, branch, 20u));
                    float yaw = (float)branch / (float)branchCount * PI2 + Rand(seed, branch, 21u) * 0.6f;
                    float rise = 0.55f + 0.5f * Rand(seed, branch, 22u);
                    float3 dir = normalize(float3(cos(yaw), rise, sin(yaw)));
                    float len = length(float2(radius, height * 0.55f)) * (0.7f + 0.3f * Rand(seed, branch, 23u));
                    local3 = float3(0.0f, baseY, 0.0f) + dir * len * s;
                    // 枝先ほど小枝で広がる
                    local3 += (float3(Rand(seed, particle, 3u), Rand(seed, particle, 4u), Rand(seed, particle, 5u)) * 2.0f - 1.0f) * radius * 0.18f * s;
                }
            }
            p = em.position + local3;

            axisA = g_camRight.xyz;
            axisB = g_camUp.xyz;
            float size = em.params.w * (0.7f + 0.6f * Rand(seed, particle, 6u));
            float2 quad = float2(vin.localPos.x, vin.localPos.y - 0.5f) * size;
            p += axisA * quad.x + axisB * quad.y;

            float fade = saturate(elapsed / TREE_FADE) * saturate((em.duration - elapsed) / TREE_FADE + 1.0f);
            float twinkle = 0.65f + 0.35f * sin(g_camPos.w * (1.5f + 3.0f * Rand(seed, particle, 7u)) + Rand(seed, particle, 8u) * PI2);
            color = (Rand(seed, particle, 9u) < 0.7f) ? em.colorA.rgb : em.colorB.rgb;
            bright = em.colorA.a * twinkle * fade;
            o.extra = float4(4.0f, 0.0f, 0.0f, 0.0f);
        }
        else if (kind == 3)
        {
            // 雪: extent の箱の上から下へ、ゆっくり降り続ける。粒ごとに降り始めをずらすので、始まった時にはもう箱全体に降っている。
            // 底まで落ちたら上へ戻り、戻るたびに横の位置を変える。duration を過ぎてから上に戻った粒は出さない(降り止む)。
            float height = max(1.0f, em.extent.y * 2.0f);
            // 粒ごとに落ちる速さを少し変える(そろって降ると板のように見える)。
            float fallSpeed = max(0.1f, em.params.z) * (0.75f + 0.5f * Rand(seed, particle, 1u));
            float period = height / fallSpeed;
            float phase = Rand(seed, particle, 0u) * period;
            float run = elapsed + phase;
            float cycle = floor(run / period);
            float local = run / period - cycle;            // 0: 箱の上 → 1: 箱の底
            float born = cycle * period - phase;            // この回に上から降り始めた時刻(始まりから)
            if (elapsed < 0.0f || born > em.duration)
            {
                o.pos = hidden;
                return o;
            }
            uint key = particle + (uint)(cycle + 4096.0f) * PARTICLES_PER_EMITTER;
            float3 top = em.position + float3((Rand(seed, key, 2u) * 2.0f - 1.0f) * em.extent.x, em.extent.y, (Rand(seed, key, 3u) * 2.0f - 1.0f) * em.extent.z);
            p = top + float3(0.0f, -height * local, 0.0f);
            // ふわふわ横に揺れる。
            float swayPhase = Rand(seed, key, 4u) * 6.2831853f;
            float swaySpeed = 0.6f + 0.8f * Rand(seed, key, 5u);
            float t = local * period;
            p.x += sin(t * swaySpeed + swayPhase) * SNOW_SWAY;
            p.z += cos(t * swaySpeed * 0.7f + swayPhase) * SNOW_SWAY * 0.6f;
            if (p.y < floorY)
            {
                o.pos = hidden;
                return o;
            }

            // いつもカメラへ向く丸い粒。
            axisA = g_camRight.xyz;
            axisB = g_camUp.xyz;
            float size = em.params.w * (0.6f + 0.8f * Rand(seed, key, 6u));
            float2 quad = float2(vin.localPos.x, vin.localPos.y - 0.5f) * size;
            p += axisA * quad.x + axisB * quad.y;

            // 箱の上と床の近くでは薄くして、湧く所・消える所を見せない。
            // カメラのすぐそばを通る粒は大きな白い玉に見えるので、近いほど薄くする。
            float camDistance = length(g_camPos.xyz - p);
            float nearFade = smoothstep(SNOW_NEAR_HIDE, SNOW_NEAR_FULL, camDistance);
            float edgeFade = saturate(local * 8.0f) * saturate((p.y - floorY) / 2.0f) * nearFade;
            color = (Rand(seed, particle, 7u) < 0.5f) ? em.colorA.rgb : em.colorB.rgb;
            bright = em.colorA.a * edgeFade;
            o.extra = float4(3.0f, 0.0f, 0.0f, 0.0f);
        }
        else if (kind == 2)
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
