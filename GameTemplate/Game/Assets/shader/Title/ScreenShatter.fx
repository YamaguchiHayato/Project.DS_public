/*!
 * @file    ScreenShatter.fx
 * @brief   タイトル開始演出用。着弾点からの鋭いヒビと白フラッシュを1枚で描く。
 * @details b0 = Sprite 標準定数 / b1 = ShatterCB（CPUから毎フレーム更新）。
 */
cbuffer LocalConstantBuffer : register(b0)
{
	float4x4 mvp;			//! MVP行列。
	float4 mulColor;		//! 乗算カラー。
	float4 screenParam;		//! スクリーン情報。
};

/*!
 * @brief ヒビ／フラッシュ制御用の拡張定数（b1）。
 */
cbuffer ShatterCB : register(b1)
{
	float2 impactUV;		//! 着弾位置（UV・0〜1）。
	float timeSec;			//! 演出開始からの経過秒。
	float crackLen;			//! ヒビの伸び（0〜1）。
	float flash;			//! 全画面白フラッシュ強度（0〜1）。
	float crackAlpha;		//! ヒビの不透明度（0〜1）。
	float2 _pad;			//! 16バイト整列用。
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

/*!
 * @brief 2Dハッシュ（0〜1）。
 */
float Hash21(float2 p)
{
	p = frac(p * float2(123.34f, 345.45f));
	p += dot(p, p + 34.345f);
	return frac(p.x * p.y);
}

/*!
 * @brief 線分 AB と点 P の最短距離を返す。
 */
float SegmentDist(float2 p, float2 a, float2 b)
{
	float2 pa = p - a;
	float2 ba = b - a;
	float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-6f), 0.0f, 1.0f);
	return length(pa - ba * h);
}

/*!
 * @brief 放射亀裂＋クモの巣亀裂＋中心の弾痕粉砕を合成した強度を返す。
 */
float CrackField(float2 uv, float2 impact, float len)
{
	/* 16:9 の横長補正をかけて真円基準で計算する。*/
	float2 aspect = float2(1.77778f, 1.0f);
	float2 p = (uv - impact) * aspect;
	float r = length(p);
	float ang = atan2(p.y, p.x);

	/* 中心の弾痕穴（白く砕けたコア＋ギザギザ縁）。*/
	float jitter = (Hash21(float2(floor(ang * 14.0f), 1.3f)) - 0.5f) * 0.012f;
	float holeEdge = 1.0f - smoothstep(0.014f + jitter, 0.022f + jitter, r);
	float holeInner = 1.0f - smoothstep(0.004f, 0.013f, r);
	float bulletHole = saturate(holeEdge * 0.95f - holeInner * 0.55f);

	/* 放射状の主亀裂（22本・距離場ベースで中心から端まで鋭く描く）。*/
	float spokes = 0.0f;
	for (int i = 0; i < 22; ++i)
	{
		float fi = (float)i;
		float a0 = (6.2831853f / 22.0f) * fi + (Hash21(float2(fi, 2.1f)) - 0.5f) * 0.22f;
		float reach = len * (0.35f + Hash21(float2(fi, 3.3f)) * 0.85f);

		/* 途中で少し折れ曲がる2段線分にしてガラスの亀裂らしさを出す。*/
		float bend = (Hash21(float2(fi, 5.7f)) - 0.5f) * 0.16f;
		float midLen = reach * 0.45f;
		float2 dir1 = float2(cos(a0), sin(a0));
		float2 dir2 = float2(cos(a0 + bend), sin(a0 + bend));
		float2 pMid = dir1 * midLen;
		float2 pEnd = pMid + dir2 * max(0.0f, reach - midLen);

		float d1 = SegmentDist(p, float2(0.0f, 0.0f), pMid);
		float d2 = SegmentDist(p, pMid, pEnd);
		float d = min(d1, d2);

		/* 中心ほど太く、先端ほど細く尖らせる。*/
		float taper = saturate(1.0f - r / max(reach, 0.001f));
		float lineW = lerp(0.0012f, 0.0038f, taper);
		float lineVal = 1.0f - smoothstep(lineW * 0.4f, lineW, d);
		spokes = max(spokes, lineVal);
	}

	/* クモの巣状の同心亀裂（5重）。*/
	float rings = 0.0f;
	for (int k = 1; k <= 5; ++k)
	{
		float fk = (float)k;
		float wobble = sin(ang * 7.0f + fk * 2.1f) * 0.008f;
		float rr = fk * 0.085f * len + wobble;
		float band = 1.0f - smoothstep(0.0008f, 0.0024f, abs(r - rr));
		float gate = step(Hash21(float2(floor(ang * 3.5f), fk)), 0.78f);
		rings = max(rings, band * gate * saturate(len * 1.5f));
	}

	return saturate(max(max(spokes, rings * 0.8f), bulletHole));
}

float4 PSMain(PSInput In) : SV_Target0
{
	float2 uv = In.uv;

	float crack = CrackField(uv, impactUV, saturate(crackLen));
	float core = exp(-length((uv - impactUV) * float2(1.77778f, 1.0f)) * 22.0f) * saturate(1.0f - timeSec * 10.0f);

	/* ガラスの亀裂らしい青白い光沢色と、全画面白フラッシュを合成する。*/
	float3 crackCol = float3(0.86f, 0.96f, 1.0f);
	float3 flashCol = float3(1.0f, 1.0f, 1.0f);

	float crackMask = saturate(max(crack * crackAlpha, core * 0.95f));
	float flashMask = saturate(flash * 0.85f);

	float outAlpha = max(crackMask, flashMask);
	float3 outRgb = lerp(crackCol, flashCol, saturate(flashMask / max(outAlpha, 1e-4f)));

	float4 tex = colorTexture.Sample(Sampler, uv);
	return float4(outRgb, outAlpha) * mulColor * tex;
}