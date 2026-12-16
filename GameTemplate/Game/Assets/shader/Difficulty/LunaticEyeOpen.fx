cbuffer LocalConstantBuffer : register(b0)
{
	float4x4 mvp;			//!< MVP行列。
	float4 mulColor;		//!< 乗算カラー。
	float4 screenParam;		//!< スクリーン情報。
};

cbuffer EffectCB : register(b1)
{
	float timeSec;			//!< 経過秒。
	float progress;			//!< 開き具合（0.0 = 完全に閉じている ～ 1.0 = 全開）。
	float centerYUv;		//!< 目の中心 UV_Y（基本 0.5）。
	float pad;				//!< パディング。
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
	float openT = saturate(progress);

	/* 目の横幅（中央ほど大きく、目頭・目尻ほど狭く開くアーチカーブ）。*/
	float dx = abs(uv.x - 0.5f) * 2.0f;
	float arch = saturate(1.0f - dx * dx * 2.2f);

	/* 開き具合に応じて上下にくり抜く高さ。*/
	float openHalfH = openT * 0.24f * arch;

	/* まぶたが閉じている中心線（画像の合わせ目に合わせて微調整可：0.52f 付近）。*/
	float splitY = 0.52f;
	float dy = uv.y - splitY;
	float absDy = abs(dy);

	/* くり抜きマスク（内側は透明にして奥の白目＆瞳を見せる）。*/
	float eyelidMask = smoothstep(openHalfH - 0.015f, openHalfH + 0.015f, absDy);

	/* めくれ上がる感じを出すため、UVを少しだけ上下へ引っ張る。*/
	float2 sampleUv = uv;
	sampleUv.y -= sign(dy) * openHalfH * 0.45f;

	float4 tex = colorTexture.Sample(Sampler, saturate(sampleUv));

	/* 全開に近づいたら閉じた目のフチをスッと消して白目ベースに馴染ませる。*/
	float fadeOut = 1.0f - smoothstep(0.82f, 1.0f, openT);
	return float4(tex.rgb, tex.a * eyelidMask * fadeOut) * mulColor;
}