/*!
 * @file    LunaticCrack.fx
 * @brief   Lunatic 亀裂用：斜めに走る鋭い亀裂から、交差して割れる亀裂を描くシェーダー。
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
	float progress;			//!< 亀裂の進行度（0.0～1.0）。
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

float CalcJaggedLine(float2 p, float2 dir, float seed, float prog)
{
	float2 n = float2(-dir.y, dir.x);
	float along = dot(p, dir);
	float across = dot(p, n);

	float reach = prog * 1.15f;
	if (abs(along) > reach)
		return 0.0f;

	float jag = abs(frac(along * 4.5f + seed) - 0.5f) * 0.09f
	          + abs(frac(along * 11.0f - seed * 1.7f) - 0.5f) * 0.035f;
	float dist = abs(across - (jag - 0.06f));

	float taper = saturate(1.0f - abs(along) / max(0.01f, reach));
	float halfWidth = lerp(0.002f, 0.010f, taper);

	return saturate(1.0f - smoothstep(halfWidth * 0.5f, halfWidth * 1.8f, dist));
}

float4 PSMain(PSInput In) : SV_Target0
{
	float2 aspect = float2(1.77778f, 1.0f);
	float2 p = (In.uv - float2(0.5f, centerYUv)) * aspect;
	float prog = saturate(progress);

	/* 1本目：斜めのメイン亀裂。*/
	float mainCrack = CalcJaggedLine(p, normalize(float2(0.42f, 0.91f)), 0.13f, saturate(prog * 1.6f));

	/* 2本目：後半で交差する横方向の亀裂。*/
	float crossProg = saturate((prog - 0.45f) * 1.9f);
	float crossCrack = CalcJaggedLine(p, normalize(float2(0.92f, -0.39f)), 0.67f, crossProg);

	float intensity = saturate(mainCrack + crossCrack);
	float3 redCol = float3(0.95f, 0.08f, 0.16f);
	float3 coreCol = float3(1.00f, 0.55f, 0.60f);
	float3 col = lerp(redCol, coreCol, smoothstep(0.65f, 1.0f, intensity));

	return float4(col, intensity) * mulColor;
}