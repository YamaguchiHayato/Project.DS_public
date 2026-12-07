/*!
 * @brief	・ｽX・ｽv・ｽ・ｽ・ｽC・ｽg・ｽp・ｽﾌシ・ｽF・ｽ[・ｽ_・ｽ[・ｽB
 */

cbuffer cb : register(b0){
	float4x4 mvp;		//・ｽ・ｽ・ｽ[・ｽ・ｽ・ｽh・ｽr・ｽ・ｽ・ｽ[・ｽv・ｽ・ｽ・ｽW・ｽF・ｽN・ｽV・ｽ・ｽ・ｽ・ｽ・ｽs・ｽ・ｽB
	float4 mulColor;	//・ｽ・ｽZ・ｽJ・ｽ・ｽ・ｽ[・ｽB
};
struct VSInput{
	float4 pos : POSITION;
	float2 uv  : TEXCOORD0;
};

struct PSInput{
	float4 pos : SV_POSITION;
	float2 uv  : TEXCOORD0;
};

Texture2D<float4> colorTexture : register(t0);	//・ｽJ・ｽ・ｽ・ｽ[・ｽe・ｽN・ｽX・ｽ`・ｽ・ｽ・ｽB
sampler Sampler : register(s0);

PSInput VSMain(VSInput In) 
{
	PSInput psIn;
	psIn.pos = mul( mvp, In.pos );
	psIn.uv = In.uv;
	return psIn;
}
float4 PSMain( PSInput In ) : SV_Target0
{
	return colorTexture.Sample(Sampler, In.uv) * mulColor;
}

// 3Dシーンに明るさ、彩度低下、周縁減光を反映する。
float4 PSWorldComposite(PSInput input) : SV_Target0
{
	float4 color = colorTexture.Sample(Sampler, input.uv); // エフェクトを加える前の3Dシーンの色。
	float intensity = saturate(mulColor.a); // 周縁減光と彩度低下を適用する強さ。
	float luminance = dot(color.rgb, float3(0.2126, 0.7152, 0.0722)); // 彩度を落とすときに使う変換先の輝度。
	color.rgb = lerp(color.rgb, luminance.xxx, 0.7 * intensity);
	float2 fromCenter = input.uv * 2.0 - 1.0; // 画面中心を原点としたUV座標。
	float vignette = smoothstep(0.28, 1.40, dot(fromCenter, fromCenter)); // 画面周縁ほど暗くするための係数。
	color.rgb *= mulColor.rgb * (1.0 - vignette * intensity * 0.72);
	return color;
}