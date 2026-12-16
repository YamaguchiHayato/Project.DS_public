/*!
 * @file    LunaticVortex.fx
 * @brief   Lunatic 決定後演出用：画面全体を巻き込む渦巻きシェーダー。
 * @details b0 = Sprite 標準定数 / b1 = VortexCB（CPUから毎フレーム更新）。
 */
cbuffer LocalConstantBuffer : register(b0)
{
	float4x4 mvp;			//!< MVP行列。
	float4 mulColor;		//!< 乗算カラー。
	float4 screenParam;		//!< スクリーン情報。
};

/*!
 * @brief 渦巻き演出制御用の拡張定数（b1）。
 */
cbuffer VortexCB : register(b1)
{
	float timeSec;			//!< 演出開始からの経過秒（秒）。
	float progress;			//!< 渦の引き込み・ねじれ進行度（0.0～1.0）。
	float centerYUv;		//!< 渦の中心 UV_Y 座標（0.0～1.0）。
	float _pad;				//!< 16バイト境界合わせ用パディング。
};

Texture2D<float4> colorTexture : register(t0);
sampler Sampler : register(s0);

struct VSInput
{
	float4 pos : POSITION;
	float2 uv : TEXCOORD0;
};

struct PSInput
{
	float4 pos : SV_POSITION;
	float2 uv : TEXCOORD0;
};

PSInput VSMain(VSInput In)
{
	PSInput o;
	o.pos = mul(mvp, In.pos);
	o.uv = In.uv;
	return o;
}

float4 PSMain(PSInput In) : SV_Target0
{
	float2 uv = In.uv;
	float2 aspect = float2(1.77778f, 1.0f);		//!< 16:9 画面のアスペクト補正係数。
	float prog = saturate(progress);

	/* 渦の中心座標からの相対ベクトル・距離・角度を求める。*/
	float2 centerUv = float2(0.5f, centerYUv);
	float2 p = (uv - centerUv) * aspect;
	float r = length(p) + 1e-4f;
	float ang = atan2(p.y, p.x);

	/* 中心に近づくほど強く渦を巻く螺旋位相（6本の渦の帯を作る）。*/
	float swirlPhase = ang * 5.0f + (10.0f / (r + 0.14f)) - timeSec * 11.0f;
	float wave = 0.5f + 0.5f * sin(swirlPhase);

	/* 渦の筋をくっきり浮かび上がらせる。*/
	float spiralLine = smoothstep(0.35f, 0.90f, wave);

	/* 中心へ吸い込まれる光の渦（r が小さいほど強く、時間とともに濃くなる）。*/
	float vortexStrength = saturate(prog * 1.6f + 0.25f);
	float centerPull = exp(-r * lerp(5.5f, 2.2f, prog)) * vortexStrength;
	float outerFade = 1.0f - smoothstep(0.65f, 1.35f, r);

	/* 渦の暗い紫〜青紫の帯と、中心へ向かう紫赤の吸い込み光を合成する。*/
	float3 outerSwirlCol = float3(0.18f, 0.08f, 0.36f);
	float3 innerSwirlCol = float3(0.68f, 0.10f, 0.24f);
	float3 col = lerp(outerSwirlCol, innerSwirlCol, saturate(centerPull + spiralLine * 0.35f));

	float alpha = saturate((spiralLine * 0.72f + centerPull * 0.65f) * outerFade * vortexStrength);

	float4 tex = colorTexture.Sample(Sampler, uv);
	return float4(col, alpha) * mulColor * tex;
}