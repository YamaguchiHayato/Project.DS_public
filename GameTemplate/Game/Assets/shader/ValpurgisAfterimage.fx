cbuffer SpriteConstants : register(b0)
{
    float4x4 mvp; // 残像の頂点座標をクリップ空間へ変換する行列。
    float4 tint; // 残像の色と透明度。
};

struct SpriteVertex
{
    float4 position : POSITION; // スプライトの頂点座標。
    float2 uv : TEXCOORD0; // 頂点のテクスチャ座標。
};

struct Pixel
{
    float4 position : SV_POSITION; // 描画するピクセルの座標。
    float2 uv : TEXCOORD0; // 頂点から補間されたテクスチャ座標。
};

// 残像スプライトの頂点をクリップ空間へ変換する。
Pixel VSMain(SpriteVertex vertex)
{
    Pixel output; // クリップ空間座標とUVをピクセル処理へ渡す。
    output.position = mul(mvp, vertex.position);
    output.uv = vertex.uv;
    return output;
}

// 輪郭がぼけた楕円の不透明度を返す。
float SoftShape(float2 uv, float2 center, float2 radius)
{
    float2 offset = (uv - center) / radius; // 楕円の中心からの距離を各軸の半径で正規化した値。
    return 1.0 - smoothstep(0.42, 1.0, dot(offset, offset));
}

// 頭・胴・脚のマスクを重ねて残像スプライトを描く。
float4 PSMain(Pixel pixel) : SV_Target0
{
    float head = SoftShape(pixel.uv, float2(0.52, 0.24), float2(0.23, 0.16)); // 頭部の輪郭。
    float body = SoftShape(pixel.uv, float2(0.48, 0.50), float2(0.43, 0.26)); // 胴体の輪郭。
    float legs = SoftShape(pixel.uv, float2(0.40, 0.73), float2(0.40, 0.18)); // 脚部の輪郭。
    return float4(tint.rgb, tint.a * max(head, max(body, legs)));
}
