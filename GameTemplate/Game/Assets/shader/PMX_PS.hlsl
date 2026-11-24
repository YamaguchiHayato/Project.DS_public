Texture2D g_albedo : register(t0);
SamplerState g_samp : register(s0);

// シーンの光（model.fx と同じ並び。C++ の Light.h の SceneLight をそのまま写している）
struct DirectionLight
{
    float3 direction;
    float3 color;
};
struct PointLight
{
    float3 position;
    float3 color;
    float range;
};
struct SpotLight
{
    float3 position;
    float3 color;
    float range;
    float3 direction;
    float angle;
};
struct HemLight
{
    float3 groundColor;
    float3 skyColor;
    float3 groundNormal;
};

// ★VS と同じ b0 を読む（ルートシグネチャは b0 を全ステージ可視にしている）。リム計算用のカメラ位置が入っている。
cbuffer VSPerDraw : register(b0)
{
    float4x4 g_world;
    float4x4 g_viewProj;
    float4x4 g_oldWorldViewProj;
    float4 g_cameraPos; // xyz=カメラ世界座標, w=リム強度

    // ここから下は PMXRender::SetSceneLighting(true) のときだけ使う（PMXRender::VSPerDraw と同じ並び）
    float4 g_lightParams; // x=1ならシーンの光で照らす, y=屋内ボリュームの倍率, z=明るさの倍率
    DirectionLight g_directionLight;
    float3 g_eyePos;
    float3 g_ambientLight;
    PointLight g_pointLight[10];
    SpotLight g_spotLight[10];
    HemLight g_hemLight;
    float4x4 g_lightViewProj; // 使わない（並びを合わせるためだけに置く）

    // ここから下は PMXRender::SetRimLook / SetHaze の値（PMXRender::VSPerDraw の末尾と同じ並び）
    float4 g_rimParams;  // xyz=リムの色, w=リムの鋭さ（大きいほど細い）
    float4 g_hazeColor;  // xyz=もやの色, w=もやの濃さ（0 でかからない）
    float4 g_hazeParams; // x=かかり始める距離, y=最大になる距離, z=かかり始める高さ, w=最大になる高さ
};

cbuffer PSMaterial : register(b1)
{
    float4 g_diffuse;
    float4 g_filterParams; // x:明るさ, y:ボケ具合
    float4 g_tintParams;   // x=1 ならテクスチャを明るさだけ(白黒)にしてから色を掛ける(PMXRender::SetMaterialColor の useLuminance)。y=1 なら加算で描く段
};

// リムライトの調整値（色と鋭さは g_rimParams。既定は白・5）
static const float  RIM_INTENSITY = 0.45;              // リムの強さ

// スポットライトの調整値（model.fx と同じ値にしておくこと）
static const float SPOT_WRAP = 0.8f;
static const float SPOT_MIN_LIGHT = 0.10f;
static const float SPOT_DIST_POW = 1.0f;
static const float SPOT_CONE_POW = 1.2f;

// シーンの光を受けた明るさ（model.fx の PSMain から法線マップ・鏡面反射・影を除いたもの）。
// 通常のモデル（銃など）と並べて描くときに、明るさをそろえるために使う。
float3 CalcSceneLight(float3 worldPos, float3 normal)
{
    float3 N = normalize(normal);

    // ディレクションライト（ランバート）とリム
    float3 lig = g_directionLight.color * max(0.0f, -dot(N, g_directionLight.direction));
    float limPower = pow(saturate(1.0f - dot(g_directionLight.direction, N)), 1.3f);
    lig += limPower * g_directionLight.color;

    // 半球ライトと環境光
    float t = (dot(N, g_hemLight.groundNormal) + 1.0f) * 0.5f;
    lig += lerp(g_hemLight.groundColor, g_hemLight.skyColor, t);
    lig += g_ambientLight;

    // 屋内ボリュームの倍率はベース光にだけ掛ける（C++ でモデルの位置について求めてある）
    lig *= g_lightParams.y;

    // ポイントライト（未使用のスロットが出たら打ち切る）
    for (int i = 0; i < 10; i++)
    {
        if (g_pointLight[i].range <= 0.0f)
        {
            break;
        }
        float3 ligDir = normalize(worldPos - g_pointLight[i].position);
        float affect = saturate(1.0f - length(worldPos - g_pointLight[i].position) / g_pointLight[i].range);
        lig += g_pointLight[i].color * max(0.0f, -dot(N, ligDir)) * pow(affect, 3.0f);
    }

    // スポットライト（手持ちライトはスロットを飛び飛びに使うので continue で飛ばす）
    for (int j = 0; j < 10; j++)
    {
        if (g_spotLight[j].range <= 0.0f)
        {
            continue;
        }
        float3 ligDir = normalize(worldPos - g_spotLight[j].position);
        float lambertWrap = saturate((-dot(N, ligDir) + SPOT_WRAP) / (1.0f + SPOT_WRAP));
        float3 diffuseSpot = g_spotLight[j].color * lambertWrap;
        float affect = pow(max(0.0f, 1.0f - length(worldPos - g_spotLight[j].position) / g_spotLight[j].range), SPOT_DIST_POW);
        float angle = abs(acos(clamp(dot(ligDir, g_spotLight[j].direction), -1.0f, 1.0f)));
        float coneAffect = pow(max(0.0f, 1.0f - angle / g_spotLight[j].angle), SPOT_CONE_POW);
        diffuseSpot *= affect * coneAffect;
        diffuseSpot = max(diffuseSpot, g_spotLight[j].color * SPOT_MIN_LIGHT * affect * coneAffect);
        lig += diffuseSpot;
    }

    return lig * g_lightParams.z;
}

// 頂点シェーダーの出力と合わせる
struct PSInput
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
    float3 worldNormal : TEXCOORD2; // ★追加: リムライト用のワールド法線

    // ★追加: ベロシティ用座標
    float4 curPos : TEXCOORD3;
    float4 prevPos : TEXCOORD4;
};

// ★追加: MRT用出力構造体
struct PSOutput
{
    float4 color : SV_TARGET0; // 今までの色 (RenderTargets[0])
    float4 velocity : SV_TARGET1; // 速度マップ (RenderTargets[1])
};

// 戻り値を float4 から PSOutput に変更
PSOutput PSMain(PSInput pin)
{
    PSOutput output;

    // --- 既存の色計算処理 ---
    float4 tex = g_albedo.SampleBias(g_samp, pin.uv, g_filterParams.y);

    // ほぼ透明な所は描かない（奥行きも書かない）。
    // 切り抜きのテクスチャ（木の枝や柵など）の透明な所が奥行きを書くと、後ろの物が描かれずに背景の色の板が残る。
    clip(tex.a * g_diffuse.a - 0.05f);

    // 材質の色を「明るさだけ」に掛ける指定なら、テクスチャを白黒にする(オレンジの電球をピンクにする、など)。
    if (g_tintParams.x > 0.5f)
    {
        tex.rgb = dot(tex.rgb, float3(0.299f, 0.587f, 0.114f)).xxx;
    }

    // 明るさ（g_filterParams.x）は色にだけ掛ける（透明度に掛けると、暗くしたモデルが透けてしまう）。
    float4 finalColor = tex * g_diffuse;
    finalColor.rgb *= g_filterParams.x;

    // シーンの光で照らす（SetSceneLighting(true) のときだけ。従来の PMX は光を受けない）
    if (g_lightParams.x > 0.5f)
    {
        finalColor.rgb *= CalcSceneLight(pin.worldPos, pin.worldNormal);
    }

  // ==========================================
    // ★★★ ここを追加：自己発光（エミッション）の限界突破 ★★★
    // ==========================================
    float emission = g_filterParams.w;
    if (emission > 0.0f)
    {
        // ★修正: テクスチャの色(finalColor)が黒くても、
        // マテリアル自体の色(g_diffuse)を足して無理やり光を引っ張り出す！
        finalColor.rgb += (finalColor.rgb + g_diffuse.rgb) * emission;
    }

    // 全体の明るさフィルターを適用（色にだけ）
    finalColor.rgb *= g_filterParams.x;

    // ==========================================
    // ★リムライト：視線と法線が垂直なほど縁を光らせる（フレネル風）
    //   g_cameraPos.w がリム強度（キャラ=1.0、ステージ/地面=0）
    // ==========================================
    if (g_cameraPos.w > 0.0f)
    {
        float3 N = normalize(pin.worldNormal);
        float3 V = normalize(g_cameraPos.xyz - pin.worldPos); // 表面→カメラ方向
        float rim = 1.0f - saturate(dot(N, V));               // 縁ほど1に近づく
        rim = pow(rim, max(g_rimParams.w, 0.5f));
        finalColor.rgb += g_rimParams.rgb * rim * RIM_INTENSITY * g_cameraPos.w;
    }

    // ==========================================
    // もや：空気に光が回った感じ。カメラから遠く、高い所ほど、もやの色に寄せる（g_hazeColor.w が 0 なら何もしない）
    // ==========================================
    if (g_hazeColor.w > 0.0f)
    {
        float dist = distance(pin.worldPos, g_cameraPos.xyz);
        float hazeRate = saturate((dist - g_hazeParams.x) / max(g_hazeParams.y - g_hazeParams.x, 1.0f));
        if (g_hazeParams.w > g_hazeParams.z)
        {
            hazeRate *= saturate((pin.worldPos.y - g_hazeParams.z) / (g_hazeParams.w - g_hazeParams.z));
        }
        float hazeAmount = saturate(hazeRate * g_hazeColor.w);
        if (g_tintParams.y > 0.5f)
        {
            // 加算で描く光(LED パネルなど)は、もやの色に寄せると黒い所までもやの色が足されて板が浮く。遠いほど光を弱めるだけにする。
            finalColor.rgb *= 1.0f - hazeAmount;
        }
        else
        {
            finalColor.rgb = lerp(finalColor.rgb, g_hazeColor.rgb, hazeAmount);
        }
    }

    // --- フォグ計算 (変更なし) ---
    //float3 eyePos = float3(0.0f, 20.0f, -100.0f);
    //float dist = distance(pin.worldPos, eyePos);
    //float fogStart = 100.0f;
    //float fogEnd = 250.0f;
    //float3 fogColor = float3(1.0f, 1.0f, 1.0f);
    //float fogFactor = saturate((dist - fogStart) / (fogEnd - fogStart));
    //finalColor.rgb = lerp(finalColor.rgb, fogColor, fogFactor);

    // ★色を構造体にセット
    output.color = finalColor;


    // ==========================================
    // ★追加: ベロシティ(速度)の計算 (変更なし)
    // ==========================================
    
    // 1. 透視除算を行い、NDC座標 (-1.0 ~ 1.0) に変換
    float2 curNDC = pin.curPos.xy / pin.curPos.w;
    float2 prevNDC = pin.prevPos.xy / pin.prevPos.w;

    // 2. 差分を取る (これが移動量)
    float2 velocity = (curNDC - prevNDC);

    // 3. UV空間 (0.0 ~ 1.0) 用に補正
    // X軸は半分に、Y軸はDirectXの座標系(上がマイナス)に合わせて反転して半分に
    velocity.x *= 0.5f;
    velocity.y *= -0.5f;

    // 4. 速度バッファに出力 (RとG成分を使用)
    // エフェクト等でマスクしたい場合は zw 成分などをフラグに使うこともあります
    // ★変更: velocityのw成分(Alpha)にフラグを出力
    // 1.0なら対象、0.0なら除外
    output.velocity = float4(velocity, 0.0f, g_filterParams.z);
    
    return output;
}