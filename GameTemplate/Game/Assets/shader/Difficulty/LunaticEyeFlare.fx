/*!
 * @file    LunaticEyeFlare.fx
 * @brief   Lunatic 眼光用：目の中心から鋭い放射状の赤い光線と粒子が飛び散るシェーダー。
 */
cbuffer LocalConstantBuffer : register(b0)
{
	float4x4 mvp;			//!< MVP行列。
	float4 mulColor;		//!< 乗算カラー。
	float4 screenParam;		//!< スクリーン情報。
};

cbuffer EffectCB : register(b1)
{
	float timeSec;			//!< 演出開始からの経過秒（秒）。
	float progress;			//!< 眼光の進行度（0.0～1.0）。
	float centerYUv;		//!< 中心 UV_Y 座標。
	float pad;				//!< パディング。
};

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

float Hash11(float n)
{
	return frac(sin(n * 127.1f) * 43758.5453f);
}

float4 PSMain(PSInput In) : SV_Target0
{
	float2 aspect = float2(1.77778f, 1.0f);
	float2 rel = (In.uv - float2(0.5f, centerYUv)) * aspect;
	float r = length(rel) + 1e-4f;
	float ang = atan2(rel.y, rel.x);
	float prog = saturate(progress);

	/* 角度方向の鋭い放射状ビーム。*/
	float rays1 = pow(0.5f + 0.5f * sin(ang * 24.0f + timeSec * 2.5f), 5.0f);
	float rays2 = pow(0.5f + 0.5f * cos(ang * 41.0f - timeSec * 4.0f), 7.0f);
	float rayMask = saturate(rays1 * 0.75f + rays2 * 0.90f);

	/* 中心から外側へ広がる範囲（外周は黒を残す）。*/
	float maxRadius = 0.25f + prog * 0.85f;
	float radialFalloff = saturate(1.0f - smoothstep(0.12f, maxRadius, r));
	float innerCut = smoothstep(0.06f, 0.18f, r);

	/* 放射状に飛び散る細かい光粒。*/
	float sector = floor((ang + 3.14159f) * 18.0f);
	float sparkDist = frac(r * 3.5f - timeSec * (1.2f + Hash11(sector) * 1.5f));
	float spark = smoothstep(0.92f, 1.0f, sparkDist) * smoothstep(0.15f, 0.95f, r) * radialFalloff;

	float intensity = saturate((rayMask * radialFalloff * innerCut * 0.85f) + spark * 0.95f);

	float3 redBeam = float3(0.92f, 0.08f, 0.16f);
	float3 whiteCore = float3(1.00f, 0.88f, 0.90f);
	float3 col = lerp(redBeam, whiteCore, smoothstep(0.55f, 1.0f, intensity));

	return float4(col * intensity, intensity) * mulColor;
}