/*!
 * @brief ローディング穴用。円のフチをなぞる爪型（三日月）ハイライト。
 * b0 = Sprite 標準 / b1 = SweepCB
 * 極座標（r, angle）で描き、sweepSpeed で弧の長さを変える。
 */
cbuffer LocalConstantBuffer : register(b0)
{
	float4x4 mvp;
	float4 mulColor;
	float4 screenParam;
};

cbuffer SweepCB : register(b1)
{
	float sweepT;		//! 0〜1。光の進み（加減速済み）。
	float clawSharp;	//! 大きいほど両端が鋭い。
	float clawGain;		//! 明るさ。
	float sweepSpeed;	//! 0〜1。速いほど弧が長い。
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
	PSInput psIn;
	psIn.pos = mul(mvp, In.pos);
	psIn.uv = In.uv;
	return psIn;
}

float4 PSMain(PSInput In) : SV_Target0
{
	/*
	 * 地球儀の経線が左→右へ横切るイメージ。
	 * s=-1 で「(」、s=0 で「|」、s=+1 で「)」に変形する。
	 */
	float2 p = (In.uv - 0.5f) * 2.0f;
	if (dot(p, p) > 1.0f)
		discard;

	/* 左端→右端へ動く係数。*/
	float s = lerp(-1.1f, 1.1f, saturate(sweepT));

	/* その高さでの円の半幅。経線の曲がり方の元。*/
	float halfSpanX = sqrt(saturate(1.0f - p.y * p.y));

	/* 光の中心X。s で弧の向きが変わる。*/
	float curveX = s * halfSpanX;

	/* ピクセルと経線との横距離。*/
	float dist = abs(p.x - curveX);

	/*
	 * 太さ:
	 *  - 上下のフチ（halfSpanX が小さい）ほど細い
	 *  - 中央付近（|s| が小さい／sweepSpeed が大きい）ほど少し太い
	 *  - 移動の端ほど細い爪型
	 */
	float poleTaper = saturate(halfSpanX);					//! 極に近いほど 0 へ。
	float travelTaper = 1.0f - saturate(abs(s) / 1.1f);		//! 端ほど細い。
	float speedBoost = lerp(0.65f, 1.15f, saturate(sweepSpeed));	//! 速いほど少し太い。

	const float BASE_HALF_WIDTH = 0.08f;					//! 基準の半幅（視認用。細ければ下げる）。
	float halfWidth = BASE_HALF_WIDTH;
	halfWidth *= max(poleTaper, 0.08f);						//! 上下で鋭く。完全0にしない。
	halfWidth *= lerp(0.45f, 1.0f, travelTaper);			//! 端で爪型に細る。
	halfWidth *= speedBoost;

	/* 中心が明るく、端へ向かって落ちる。*/
	float lineIntensity = 1.0f - saturate(dist / max(halfWidth, 1e-4f));
	lineIntensity = pow(saturate(lineIntensity), max(clawSharp, 1.0f));

	float claw = saturate(lineIntensity * clawGain);
	if (claw < 0.01f)
		discard;

	float4 tex = colorTexture.Sample(Sampler, In.uv);
	float3 rgb = tex.rgb * mulColor.rgb;
	float a = claw * mulColor.a * max(tex.a, 0.85f);
	return float4(rgb, a);
}