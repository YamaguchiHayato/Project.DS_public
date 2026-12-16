/*!
 * @file    LunaticSwirlWarp.fx
 * @brief   Lunatic 吸い込み用：UI テクスチャの見た目を渦巻き状にねじりながら中心へ引き込むシェーダー。
 * @details b0 = Sprite 標準定数 / b1 = EffectCB（LunaticEffectSprite と同一レイアウト）。
 */
cbuffer LocalConstantBuffer : register(b0)
{
	float4x4 mvp;			//!< MVP行列。
	float4 mulColor;		//!< 乗算カラー。
	float4 screenParam;		//!< スクリーン情報。
};

/*!
 * @brief 渦巻き変形制御用の拡張定数（b1）。
 */
cbuffer EffectCB : register(b1)
{
	float timeSec;			//!< 演出開始からの経過秒（秒）。
	float progress;			//!< 吸い込み・ねじれの進行度（0.0～1.0）。
	float centerYUv;		//!< 渦の中心 UV_Y 座標（0.0～1.0）。
	float pad;				//!< 16バイト境界合わせ用パディング。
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

	/* 渦の中心座標からの相対ベクトルと極座標（距離 r・角度 ang）を求める。*/
	float2 centerUv = float2(0.5f, centerYUv);
	float2 rel = (uv - centerUv) * aspect;
	float r = length(rel) + 1e-4f;

	/* 進行度（prog）に応じて渦のねじれを強くし、中心へ向かって引き込む。*/
	float swirlAngle = (prog * 7.5f) / (r + 0.25f) + prog * 2.5f - timeSec * 2.0f;
	float cosA = cos(swirlAngle);
	float sinA = sin(swirlAngle);

	/* 中心へ吸い込まれるようにサンプリング座標を外側へ広げて見かけ上を縮める。*/
	float zoomOut = 1.0f + prog * 1.4f;
	float2 pulled = rel * zoomOut;
	float2 twisted = float2(
		pulled.x * cosA - pulled.y * sinA,
		pulled.x * sinA + pulled.y * cosA
	);

	float2 sampleUv = centerUv + (twisted / aspect);

	/* テクスチャ範囲外は透明にし、吸い込み終盤で黒（虚無）へスッと消す。*/
	float inside = step(0.0f, sampleUv.x) * step(sampleUv.x, 1.0f)
	             * step(0.0f, sampleUv.y) * step(sampleUv.y, 1.0f);
	float alphaFade = saturate(1.0f - prog * prog);

	float4 tex = colorTexture.Sample(Sampler, saturate(sampleUv));
	return float4(tex.rgb, tex.a * inside * alphaFade) * mulColor;
}