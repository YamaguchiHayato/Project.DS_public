/*!
 * @file    LunaticTearMask.fx
 * @brief   Lunatic 決定後演出用：ギザギザの裂け目くり抜き黒マスクシェーダー。
 * @details b0 = Sprite 標準定数 / b1 = TearMaskCB（CPUから毎フレーム更新）。
 */
cbuffer LocalConstantBuffer : register(b0)
{
	float4x4 mvp;			//!< MVP行列。
	float4 mulColor;		//!< 乗算カラー。
	float4 screenParam;		//!< スクリーン情報。
};

/*!
 * @brief 裂け目黒マスク制御用の拡張定数（b1）。
 */
cbuffer TearMaskCB : register(b1)
{
	float timeSec;			//!< 演出開始からの経過秒（秒）。
	float progress;			//!< 裂け目の開き具合（0.0～1.0）。
	float centerYUv;		//!< 裂け目中心の UV_Y 座標（0.0～1.0）。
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

	/* 裂け目中心からの角度と距離を算出し、ギザギザに裂けるエッジ半径を作る。*/
	float2 centerUv = float2(0.5f, centerYUv);
	float2 p = (uv - centerUv) * aspect;
	float ang = atan2(p.y, p.x);

	float jagged = sin(ang * 16.0f + timeSec * 14.0f) * 0.075f
	             + cos(ang * 29.0f - timeSec * 9.0f) * 0.035f
	             + sin(uv.y * 44.0f) * 0.02f;
	float openR = lerp(0.01f, 0.44f, prog) + jagged;
	float d = length(p);

	/* 裂け目の内側は透明にして奥の目を見せ、外側は黒マスクで覆う。*/
	float outerBlack = smoothstep(openR - 0.025f, openR + 0.025f, d);
	/* 裂け目の境界線には鋭い赤色の縁取りを付ける。*/
	float tearEdge = 1.0f - smoothstep(0.0f, 0.014f, abs(d - openR));

	float3 rgb = lerp(float3(0.0f, 0.0f, 0.0f), float3(0.95f, 0.08f, 0.12f), tearEdge * 0.85f);
	float alpha = saturate(max(outerBlack, tearEdge * 0.9f));

	float4 tex = colorTexture.Sample(Sampler, uv);
	return float4(rgb, alpha) * mulColor * tex;
}