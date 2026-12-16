cbuffer LocalConstantBuffer : register(b0)
{
	float4x4 mvp;			//!< MVP行列。
	float4 mulColor;		//!< 乗算カラー。
	float4 screenParam;		//!< スクリーン情報。
};

cbuffer EffectCB : register(b1)
{
	float timeSec;			//!< 演出開始からの経過秒（秒）。
	float progress;			//!< 1拍（0.82秒）内の進行度（0.0～1.0）。
	float centerYUv;		//!< 波動の中心 UV_Y 座標（0.0～1.0）。
	float pad;				//!< 16バイト境界合わせ用パディング。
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

float4 PSMain(PSInput In) : SV_Target0
{
	float2 aspect = float2(1.77778f, 1.0f);
	float beatT = saturate(progress);

	float2 rel = (In.uv - float2(0.5f, centerYUv)) * aspect;
	float r = length(rel) + 1e-4f;
	float ang = atan2(rel.y, rel.x);

	/* 「ドクン」の瞬間に勢いよく広がり、拍の終わりでスッと消える。*/
	float ease = 1.0f - pow(1.0f - beatT, 2.8f);
	float wobble = 0.014f * sin(ang * 14.0f + beatT * 10.0f)
	             + 0.008f * cos(ang * 23.0f - beatT * 8.0f);
	float targetRadius = 0.04f + ease * 0.72f + wobble;

	float dist = abs(r - targetRadius);
	float ringWidth = lerp(0.026f, 0.008f, beatT);
	float ring = smoothstep(ringWidth, 0.0f, dist);
	float fade = sin(beatT * 3.14159265f);

	/* 鳴った直後だけ中心が強く光る。*/
	float corePulse = exp(-beatT * 7.0f);
	float coreGlow = smoothstep(0.11f, 0.0f, r) * corePulse * 0.85f;

	float intensity = saturate(ring * fade * 1.1f + coreGlow);
	float3 outerCol = float3(0.88f, 0.06f, 0.14f);
	float3 innerCol = float3(1.00f, 0.75f, 0.78f);
	float3 col = lerp(outerCol, innerCol, saturate(intensity * 0.75f));

	return float4(col * intensity, intensity) * mulColor;
}