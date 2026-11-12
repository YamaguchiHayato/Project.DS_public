////////////////////////////////////////////////
// モデルシェーダー
////////////////////////////////////////////////

////////////////////////////////////////////////
// 調整用パラメータ(ここだけ触れば見た目を変えられる)
////////////////////////////////////////////////
// スポットライト: ラップ拡散の強さ。0で通常のランバート、大きいほど浅い角度の面が明るくなる。(0.3〜0.8)
static const float SPOT_WRAP = 0.8f;
// スポットライト: 円錐の内側に必ず入れる最低限の明るさ。0で無効。(0.0〜0.25)
static const float SPOT_MIN_LIGHT = 0.10f;
// スポットライト: 距離減衰の鋭さ。大きいほど遠くが急に暗くなる。(1.0〜3.0)
static const float SPOT_DIST_POW = 1.0f;
// スポットライト: 円錐の縁の鋭さ。大きいほど縁がくっきりする。(0.5〜2.0)
static const float SPOT_CONE_POW = 1.2f;

//スキニング用の頂点データをひとまとめ。
struct SSkinVSIn
{
    int4 Indices : BLENDINDICES0;
    float4 Weights : BLENDWEIGHT0;
};
//頂点シェーダーの入力
struct SVSIn
{
    float4 pos : POSITION; //位置
    float3 normal : NORMAL; //法線
    float2 uv : TEXCOORD0; //UV
    float3 tangent : TANGENT; //接ベクトル
    float3 biNormal : BINORMAL; //従ベクトル
    SSkinVSIn skinVert; //スキン用のデータ
};
//ピクセルシェーダーの入力
struct SPSIn
{
    float4 pos : SV_POSITION; //位置
    float3 normal : NORMAL; //法線
    float2 uv : TEXCOORD0; //UV
    float3 tangent : TANGENT; //接ベクトル
    float3 biNormal : BINORMAL; //従ベクトル
    float3 worldPos : TEXCOORD1; //ワールド空間座標
    float3 normalInView : TEXCOORD2; //カメラ空間の法線
    float4 posInLVP : TEXCOORD3; //ライトビュースクリーン空間でのピクセルの座標
};

struct SPSOut
{
    float4 color : SV_Target0;
};


//ディレクションライト
struct DirectionLight
{
    float3 direction; //ライトの方向
    float3 color; //ライトのカラー
};

//ポイントライト
struct PointLight
{
    float3 position; //ライトの位置
    float3 color; //ライトのカラー
    float range; //ライトの影響範囲
};

//スポットライト
struct SpotLight
{
    float3 position; //ライトの位置
    float3 color; //ライトのカラー
    float range; //ライトの影響範囲
    float3 direction; //ライトの放射方向
    float angle; //ライトの放射角度(ラジアン)
};

//半球ライト
//屋内ボリュームの最大数。Light.h の kIndoorVolumeMax と必ず同じ数にすること。
static const int INDOOR_VOLUME_MAX = 4;

//屋内ボリューム(この箱の中だけベース光を弱める)
//並びは C++ 側の IndoorVolume と合わせてあるので、順番を入れ替えないこと。
struct IndoorVolume
{
    float3 boxMin; //箱の最小座標(ワールド)
    float feather; //箱の端から内側へこの距離で倍率が変わり切る
    float3 boxMax; //箱の最大座標(ワールド)
    float scale; //箱の中でのベース光の倍率(1.0で無効)
};

struct HemLight
{
    float3 groundColor; //地面色
    float3 skyColor; //天球色
    float3 groundNormal; //地面の法線
};

//モデル用の定数バッファ
cbuffer ModelCb : register(b0)
{
    float4x4 mWorld;
    float4x4 mView;
    float4x4 mProj;
};


//ライトの定数バッファ(C++側の ModelRender::EnModelExpandCB と同じ並びにすること)
cbuffer DirectionLightCb : register(b1)
{
    DirectionLight directionLight; //ディレクションライト
    float3 eyePos; //視点の位置
    float3 ambientLig; //環境光
    PointLight pointLight[10]; //ポイントライト
    SpotLight spotLight[10]; //スポットライト
    HemLight hemLight; //半球ライト
    float4x4 mLVP; //ライトビュースクリーン

    float modelAlpha; //モデルのアルファ値。
    float modelRimStrength; //視線に対するリムライトの強さ(0で無効)。
    float modelRimPower; //リムライトの絞り(大きいほど縁の細いところだけが光る)。
    float modelRimPadding;

    //屋内ボリューム
    IndoorVolume indoorVolumes[INDOOR_VOLUME_MAX];
    int indoorVolumeCount; //実際に使っている数
    float3 indoorCountPadding;

    float3 modelRimColor; //リムライトの色。
    float modelRimColorPadding;
}

////////////////////////////////////////////////
// グローバル変数
////////////////////////////////////////////////
Texture2D<float4> g_albedo : register(t0); //アルベドマップ
Texture2D<float4> g_normalMap : register(t1); //法線マップ
Texture2D<float4> g_specularMap : register(t2); //スペキュラマップ
Texture2D<float4> g_shadowMap : register(t10); //シャドウマップ
StructuredBuffer<float4x4> g_boneMatrix : register(t3); //ボーン行列
sampler g_sampler : register(s0);

////////////////////////////////////////////////
// 関数宣言
////////////////////////////////////////////////
float3 CalcLambertDiffuse(float3 lightDirection, float3 lightColor, float3 normal);
float3 CalcPhongSpecular(float3 lightDirection, float3 lightColor, float3 worldPos, float3 normal, float specular);
float3 CalcLigFromDirectionLight(SPSIn psIn, float3 normal, float specular);
float3 CalcLigFromPointLight(SPSIn psIn, int num, float3 normal, float specular);
float3 CalcLigFromSpotLight(SPSIn psIn, int num, float3 normal, float specular);
float3 CalcLimPower(SPSIn psIn);
float3 CalcLigFromHemiSphereLight(SPSIn psIn);
float3 CalcNormalMap(SPSIn psIn);
float CalcSpeculerMap(SPSIn psIn);
float CalcShadowMap(SPSIn psIn);

/// <summary>
/// スキン行列を計算する。
/// </summary>
float4x4 CalcSkinMatrix(SSkinVSIn skinVert)
{
    float4x4 skinning = 0;
    float w = 0.0f;
	[unroll]
    for (int i = 0; i < 3; i++)
    {
        skinning += g_boneMatrix[skinVert.Indices[i]] * skinVert.Weights[i];
        w += skinVert.Weights[i];
    }
    
    skinning += g_boneMatrix[skinVert.Indices[3]] * (1.0f - w);
	
    return skinning;
}

/// <summary>
/// 長さ0のベクトルは0のまま返す正規化。
/// </summary>
/// <remarks>
/// normalize は長さ0のベクトルで 0÷0 になり NaN を返す。NaN の画素はブルームが
/// 縦横にぼかして黒い四角に広げてしまう。エンジン(TkmFile)は、UV がつぶれた三角形では
/// 接線・従法線を0にし、面積の無い三角形しか持たない頂点では法線を0にする。
/// UV を1点に固めたモデル(色見本のテクスチャを使う銃など)や、銃口の小さな部品がそれに当たる。
/// 接線・従法線は0のままでも、法線マップが平らなら CalcNormalMap の結果は元の法線と同じになる。
/// 法線が0の頂点は数画素ぶんの小さな部品だけで、光の計算に NaN が出なければ見た目には分からない。
/// mul の結果の型を変えないよう、float3 と float4 の両方を用意している。
/// </remarks>
float3 SafeNormalize(float3 v)
{
    float lengthSq = dot(v, v);
    return (lengthSq > 1.0e-12f) ? v * rsqrt(lengthSq) : float3(0.0f, 0.0f, 0.0f);
}

float4 SafeNormalize(float4 v)
{
    float lengthSq = dot(v, v);
    return (lengthSq > 1.0e-12f) ? v * rsqrt(lengthSq) : float4(0.0f, 0.0f, 0.0f, 0.0f);
}

/// <summary>
///  頂点シェーダーのコア関数。
/// </summary>
SPSIn VSMainCore(SVSIn vsIn, uniform bool hasSkin)
{
    SPSIn psIn;
    float4x4 m;
    if (hasSkin)
    {
        m = CalcSkinMatrix(vsIn.skinVert);
    }
    else
    {
        m = mWorld;
    }
    psIn.pos = mul(m, vsIn.pos); //モデルの頂点をワールド座標系に変換。
    psIn.worldPos = psIn.pos;
    float4 worldPos = psIn.pos;
    psIn.pos = mul(mView, psIn.pos); //ワールド座標系からカメラ座標系に変換。
    psIn.pos = mul(mProj, psIn.pos); //カメラ座標系からスクリーン座標系に変換。

    psIn.normal = SafeNormalize(mul(m, vsIn.normal)); //面積の無い面しか持たない頂点でも NaN にしない。
    psIn.tangent = SafeNormalize(mul(m, vsIn.tangent)); //接線が0の頂点でも NaN にしない。
    psIn.biNormal = SafeNormalize(mul(m, vsIn.biNormal)); //従法線も同じ。
    psIn.uv = vsIn.uv;
    
    psIn.normalInView = mul(mView, psIn.normal); //カメラ空間の法線を求める。
    psIn.posInLVP = mul(mLVP, worldPos);

    return psIn;
}

/// <summary>
/// スキンなしメッシュ用の頂点シェーダーのエントリー関数。
/// </summary>
SPSIn VSMain(SVSIn vsIn)
{
    return VSMainCore(vsIn, false);
}
/// <summary>
/// スキンありメッシュの頂点シェーダーのエントリー関数。
/// </summary>
SPSIn VSSkinMain(SVSIn vsIn)
{
    return VSMainCore(vsIn, true);
}


/// <summary>
/// ピクセルシェーダーのコア関数。
/// </summary>
SPSOut PSMain(SPSIn psIn, int isShadowReceiver) : SV_Target0
{
    SPSOut shadowColor;
    
    //法線マップの計算
    float3 normalMap = CalcNormalMap(psIn);
  
    //スペキュラマップの計算
    float speculerMap = CalcSpeculerMap(psIn);
    
    //ディレクションライトの計算
    float3 directionLig = CalcLigFromDirectionLight(psIn, normalMap, speculerMap);

    //リムライトの計算
    float3 limColor = CalcLimPower(psIn);

    //半球ライトの計算
    float3 hemiLight = CalcLigFromHemiSphereLight(psIn);

    //屋内ボリュームによるベース光の倍率を求める。
    //箱の端から内側へfeather進むまでに、倍率が1.0からscaleへ滑らかに変わる。
    //出入口でパッと切り替わらないよう、feather は人の身長より大きめにしておく。
    //箱が重なっている場所では、一番暗い倍率を採用する。
    float baseScale = 1.0f;
    for (int v = 0; v < indoorVolumeCount; v++)
    {
        //倍率1.0の箱は何もしないので飛ばす。
        if (indoorVolumes[v].scale >= 1.0f)
        {
            continue;
        }

        float3 d = min(psIn.worldPos - indoorVolumes[v].boxMin,
                       indoorVolumes[v].boxMax - psIn.worldPos);
        float edge = min(d.x, min(d.y, d.z));
        float volumeScale = lerp(1.0f, indoorVolumes[v].scale,
                                 saturate(edge / max(indoorVolumes[v].feather, 0.001f)));

        baseScale = min(baseScale, volumeScale);
    }

    //最終的な光を求める(ベース光にだけ倍率を掛ける)
    float3 finalLig = (directionLig + ambientLig + hemiLight + limColor) * baseScale;

    //ポイントライトを足す(未使用スロットが出たら打ち切る)
    for (int i = 0; i < 10; i++)
    {
        if (pointLight[i].range <= 0.0f)
        {
            break;
        }
        finalLig += CalcLigFromPointLight(psIn, i, normalMap, speculerMap);
    }
    
    //スポットライトを足す(手持ちライトはスロット9を使う)。
    //スロットは飛び飛びに使うので、break ではなく continue で飛ばす。
    for (int j = 0; j < 10; j++)
    {
        if (spotLight[j].range <= 0.0f)
        {
            continue;
        }
        finalLig += CalcLigFromSpotLight(psIn, j, normalMap, speculerMap);
    }
   
    float4 albedoColor = g_albedo.Sample(g_sampler, psIn.uv);
    
    //最終出力カラーに光を乗算する
    albedoColor.xyz *= finalLig;
 
    float shadow = 1.0f;
    //影を受け取るなら。
    if (isShadowReceiver == 1)
    {
        shadow = CalcShadowMap(psIn);
    }
    
    //影のカラーを乗算。
    albedoColor.xyz *= shadow;

    //視線に対するリムライト(カメラから見た輪郭を光らせて、暗い背景から浮かせる)。
    //上の CalcLimPower は光の向き基準なので、カメラから見た縁は光らない。こちらは視線基準。
    //黒い物でも縁が光るよう、アルベドには掛けずに足す。強さ0(既定)のモデルは何も変わらない。
    if (modelRimStrength > 0.0f)
    {
        float3 normalInView = SafeNormalize(psIn.normalInView);
        float rim = pow(1.0f - saturate(-normalInView.z), modelRimPower);
        albedoColor.rgb += modelRimColor * (rim * modelRimStrength);
    }
    
    //// ==========================================
    //// フォグの計算(今は無効)
    //// ==========================================
    //float dist = distance(psIn.worldPos, eyePos);
    //float fogStart = 100.0f;
    //float fogEnd = 400.0f;
    //float3 fogColor = float3(0.8f, 0.8f, 0.9f);
    //float fogFactor = saturate((dist - fogStart) / (fogEnd - fogStart));
    //albedoColor.rgb = lerp(albedoColor.rgb, fogColor, fogFactor);
    //// ==========================================
    
    albedoColor.rgb *= modelAlpha;
    albedoColor.a = modelAlpha;
    shadowColor.color = albedoColor;

    return shadowColor;
}

SPSOut PSShadowRecieverMain(SPSIn psIn) : SV_Target0
{
    return PSMain(psIn, 1);
}

SPSOut PSNormalMain(SPSIn psIn) : SV_Target0
{
    return PSMain(psIn, 0);
}

//拡散反射光
float3 CalcLambertDiffuse(float3 lightDire, float3 lightColor, float3 normal)
{
    float t = dot(normal, lightDire) * -1.0f;

    t = saturate(t);

    return lightColor * t;
}

//鏡面反射光
float3 CalcPhongSpecular(float3 lightDirection, float3 lightColor, float3 worldPos, float3 normal, float specular)
{
    //反射ベクトルを求める
    float3 refVec = reflect(lightDirection, normal);

    //光が当たったサーフェイスから視点に伸びるベクトルを求める
    float3 toEye = eyePos - worldPos;
    toEye = normalize(toEye);

    //鏡面反射の強さを求める
    float t = dot(refVec, toEye);

    //鏡面反射の強さを0以上の数値にする
    t = max(0.0f, t);

    //鏡面反射の強さを絞る
    t = pow(t, 5.0f);

    float3 specLig = lightColor * t;
    
    //鏡面反射光
    return specLig;
}

//ディレクションライト
float3 CalcLigFromDirectionLight(SPSIn psIn, float3 normal, float specular)
{
    //拡散反射光を求める
    float3 diffDirection = CalcLambertDiffuse(directionLight.direction, directionLight.color, normal);

    //最終的な光(鏡面反射は今は使わない)
    return diffDirection;
}

//ポイントライト
float3 CalcLigFromPointLight(SPSIn psIn, int num, float3 normal, float specular)
{
    //このサーフェイスに入射しているポイントライトの光の向きを計算する
    float3 ligDir = psIn.worldPos - pointLight[num].position;
    //正規化
    ligDir = normalize(ligDir);
    
    //減衰なしの拡散反射光を計算する
    float3 diffusePoint = CalcLambertDiffuse(ligDir, pointLight[num].color, normal);
    
    //減衰なしの鏡面反射光を計算する
    float3 specularPoint = CalcPhongSpecular(ligDir, pointLight[num].color, psIn.worldPos, normal, specular);
    
    //ポイントライトとの距離を計算する
    float distance = length(psIn.worldPos - pointLight[num].position);
    
    //影響率は距離に比例して小さくなっていく
    float affect = 1.0f - 1.0f / pointLight[num].range * distance;
    
    //影響力がマイナスにならないように補正をかける
    if (affect < 0.0f)
    {
        affect = 0.0f;
    }
    
    //影響を指数関数的にする
    affect = pow(affect, 3.0f);
    
    //拡散反射光と鏡面反射光に減衰率を乗算して影響を弱める
    diffusePoint *= affect;
    specularPoint *= affect;
    
    //最終的な光
    return diffusePoint + specularPoint;
}

//スポットライト
float3 CalcLigFromSpotLight(SPSIn psIn, int num, float3 normal, float specular)
{
    //サーフェイスに入射するスポットライトの光の向きを計算する
    float3 ligDir = psIn.worldPos - spotLight[num].position;
    //正規化
    ligDir = normalize(ligDir);
    
    //拡散反射光を求める(ラップ拡散)。
    //通常のランバートだと、床のように浅い角度で当たる面が真っ黒になるため、
    //光が少し回り込むようにして、浅い角度の面にも光を残す。
    float nDotL = dot(normal, ligDir) * -1.0f;
    float lambertWrap = saturate((nDotL + SPOT_WRAP) / (1.0f + SPOT_WRAP));
    float3 diffuseSpot = spotLight[num].color * lambertWrap;
    
    //スポットライトとの距離を計算する
    float distance = length(psIn.worldPos - spotLight[num].position);
    
    //影響率は距離に比例して小さくなっていく
    float affect = 1.0f - 1.0f / spotLight[num].range * distance;
    
    //影響力がマイナスにならないように補正をかける
    if (affect < 0.0f)
    {
        affect = 0.0f;
    }
    
    //影響を指数関数的にする
    affect = pow(affect, SPOT_DIST_POW);
    
    //拡散反射光に距離の減衰率を乗算して影響を弱める
    diffuseSpot *= affect;
    
    //入射光と射出方向の角度を求める
    float angle = dot(ligDir, spotLight[num].direction);
    //acos() の定義域(-1〜1)に収める。外れると NaN になる。
    angle = abs(acos(clamp(angle, -1.0f, 1.0f)));
    
    //角度に比例して小さくなっていく影響率を計算する
    float coneAffect = 1.0f - 1.0f / spotLight[num].angle * angle;
    
    //影響力がマイナスにならないように補正をかける
    if (coneAffect < 0.0f)
    {
        coneAffect = 0.0f;
    }
    
    //影響を指数関数的にする
    coneAffect = pow(coneAffect, SPOT_CONE_POW);
    
    //角度による影響率を乗算して、影響を弱める
    diffuseSpot *= coneAffect;
    
    //円錐の内側には、面の向きに関係なく最低限の明るさを入れる(距離と円錐の減衰は受ける)
    diffuseSpot = max(diffuseSpot, spotLight[num].color * SPOT_MIN_LIGHT * affect * coneAffect);
    
    //最終的な光(鏡面反射は今は使わない)
    return diffuseSpot;
}

//リムライト
float3 CalcLimPower(SPSIn psIn)
{
    //サーフェイスの法線と光の入射方向に依存するリムの強さを求める
    float power1 = 1.0f - max(0.0f, dot(directionLight.direction, psIn.normal));
    
    //最終的なリムの強さを求める
    float limPower = power1;
    
    //pow()を使用し強さの変化を指数関数的にする
    limPower = pow(limPower, 1.3f);
    
    //最終的な光
    float3 limColor = limPower * directionLight.color;
    
    return limColor;
}

//半球ライト。
float3 CalcLigFromHemiSphereLight(SPSIn psIn)
{
    //サーフェイスの法線と地面の法線との内積を計算する
    float t = dot(psIn.normal, hemLight.groundNormal);
    
    //内積の結果を0～1の範囲に変換
    t = (t + 1.0f) / 2.0f;
    
    //最終的な光
    float3 hemiLight = lerp(hemLight.groundColor, hemLight.skyColor, t);

    return hemiLight;
}

//法線マップ
float3 CalcNormalMap(SPSIn psIn)
{
    float3 normal = psIn.normal;

    //法線マップからタンジェントスペースの法線をサンプリングする
    float3 localNormal = g_normalMap.Sample(g_sampler, psIn.uv).xyz;

    //タンジェントスペースの法線を0～1の範囲から-1～1の範囲に復元する
    localNormal = (localNormal - 0.5f) * 2.0f;

    //タンジェントスペースの法線をワールドスペースに変換する
    normal = psIn.tangent * localNormal.x
            + psIn.biNormal * localNormal.y
            + normal * localNormal.z;
    
    return normal;
}

//スペキュラマップ
float CalcSpeculerMap(SPSIn psIn)
{
    //スペキュラマップからスペキュラ反射の強さをサンプリング
    float specPower = g_specularMap.Sample(g_sampler, psIn.uv).r;
    
    return specPower;
}

//シャドウ
float CalcShadowMap(SPSIn psIn)
{
    float2 shadowUV = psIn.posInLVP.xy / psIn.posInLVP.w;
    shadowUV *= float2(0.5f, -0.5f);
    shadowUV += 0.5f;
    
    float shadowMap = 1.0f;
    float zInLVP = psIn.posInLVP.z / psIn.posInLVP.w;
    if (shadowUV.x >= 0.0f && shadowUV.x <= 1.0f && shadowUV.y >= 0.0f && shadowUV.y <= 1.0f)
    {
        //シャドウマップから深度をサンプリング
        float zInShadowMap = g_shadowMap.Sample(g_sampler, shadowUV).r;
        if (zInLVP > zInShadowMap)
        {
            shadowMap = 0.5f; //影が落ちている。
        }
    }
    
    return shadowMap;
}
