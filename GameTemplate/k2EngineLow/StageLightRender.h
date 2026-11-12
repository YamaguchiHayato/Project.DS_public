#pragma once
#include <vector>
#include <memory>
#include <DirectXMath.h>
#include "Graphics/RenderContext.h"
#include "Graphics/DescriptorHeap.h"

namespace nsK2EngineLow {
    class VertexBuffer;
    class IndexBuffer;
    class ConstantBuffer;
    class StructuredBuffer;
    class RootSignature;
    class PipelineState;

    // ライブのステージ照明を描くクラス。
    // 暗い背景・床・奥の LED ウォールと、ムービングライトのビーム・床に落ちる光の輪・灯体の光の玉を描く。
    // ビームは毎フレーム一覧を渡し直す（向き・色・明るさを曲に合わせて動かすため）。
    // ビーム・光の輪・光の玉は同じ一覧から GPU インスタンシングで描くので、本数が増えてもドローコールは増えない。
    // RenderingEngine::SetStageLightObject で登録すると、PMX の直後・ブルームの前に描かれる（光がブルームでにじむ）。
    class StageLightRender
    {
    public:
        // ビーム1本ぶん（シェーダーの Beam と同じ並び。64バイト）
        struct Beam
        {
            DirectX::XMFLOAT3 origin = { 0.0f, 0.0f, 0.0f };       // 灯体の位置
            float             length = 100.0f;                      // ビームの長さ
            DirectX::XMFLOAT3 direction = { 0.0f, -1.0f, 0.0f };    // 向き（長さ1）
            float             tanHalfAngle = 0.08f;                 // 広がり（半角の tan）
            DirectX::XMFLOAT4 color = { 1.0f, 1.0f, 1.0f, 1.0f };   // rgb: 色, a: 明るさ
            DirectX::XMFLOAT4 params = { 0.4f, 3.0f, 1.0f, 0.0f };  // x: 根元の太さ, y: 光の玉の大きさ, z: 光の輪の明るさの倍率, w: 未使用
        };

        // ステージ全体の見た目
        struct Settings
        {
            DirectX::XMFLOAT4 backdropTop = { 0.02f, 0.02f, 0.06f, 1.0f };     // 背景の上の色
            DirectX::XMFLOAT4 backdropBottom = { 0.0f, 0.0f, 0.0f, 1.0f };     // 背景の下の色
            DirectX::XMFLOAT4 floorRect = { -50.0f, -20.0f, 50.0f, 80.0f };   // 床の範囲 x0, z0, x1, z1
            float floorY = 0.0f;                                                // 床の高さ
            DirectX::XMFLOAT4 floorColor = { 0.03f, 0.03f, 0.04f, 1.0f };      // 床の色
            DirectX::XMFLOAT4 edgeColor = { 0.3f, 0.5f, 1.0f, 1.0f };          // 床の前の縁の光の色（a: 明るさ）
            float edgeWidth = 1.5f;                                             // 床の前の縁の光の幅
            float poolIntensity = 1.0f;                                         // 床に落ちる光の輪の明るさ
            float hazeDensity = 0.6f;                                           // ビームのもやの揺らぎ（0: 均一, 1: 強く揺らぐ）
            bool  drawWall = true;                                              // 奥の LED ウォールを描くか
            DirectX::XMFLOAT4 wallRect = { -60.0f, 5.0f, 60.0f, 50.0f };      // LED ウォールの範囲 x0, y0, x1, y1
            float wallZ = 100.0f;                                               // LED ウォールの奥行き
            float wallIntensity = 0.6f;                                         // LED ウォールの明るさ
            float wallSpeed = 1.0f;                                             // LED ウォールの模様の流れる速さ
            float wallCellSize = 1.2f;                                          // LED ウォールの粒の間隔
            DirectX::XMFLOAT4 wallColorA = { 0.2f, 0.4f, 1.0f, 1.0f };         // LED ウォールの色1
            DirectX::XMFLOAT4 wallColorB = { 1.0f, 0.2f, 0.6f, 1.0f };         // LED ウォールの色2
        };

        StageLightRender() = default;
        ~StageLightRender(); // unique_ptr<StructuredBuffer>(前方宣言)のため定義は.cpp側

        // ビームの最大本数を決めて初期化（rtvFmt/dsvFmt はメインRTに合わせる）
        bool Init(int maxBeams, DXGI_FORMAT rtvFmt, DXGI_FORMAT dsvFmt);
        // このフレームのビームを渡す（最大本数を超えたぶんは捨てる）
        void SetBeams(const std::vector<Beam>& beams);
        // 見た目の設定（毎フレーム書き換えてよい）
        Settings& GetSettings() { return m_settings; }
        // もやと LED ウォールを動かす時間（秒）
        void SetTime(float time) { m_time = time; }
        // 3Dパス（PMX描画の後・ブルーム前）で呼ぶ。描き込み先は呼び出し側が設定しておくこと
        void Draw(RenderContext& rc);
        void Destroy();
        bool IsValid() const { return m_psoAdd != nullptr; }

    private:
        // 描くもの（シェーダーの g_mode.x と一致）
        enum EnDraw { DRAW_BACKDROP, DRAW_FLOOR, DRAW_POOL, DRAW_BEAM, DRAW_HEAD, DRAW_WALL, DRAW_NUM };

        // b0 定数（シェーダーの StageLightGlobal と一致）
        struct GlobalCB
        {
            DirectX::XMFLOAT4X4 viewProj;
            DirectX::XMFLOAT4   camPos;
            DirectX::XMFLOAT4   camRight;
            DirectX::XMFLOAT4   camUp;
            DirectX::XMFLOAT4   mode;
            DirectX::XMFLOAT4   floorRect;
            DirectX::XMFLOAT4   floorParams;
            DirectX::XMFLOAT4   colorA;
            DirectX::XMFLOAT4   colorB;
            DirectX::XMFLOAT4   wallRect;
            DirectX::XMFLOAT4   wallParams;
        };
        struct MeshVertex { float pos[2]; float uv[2]; };

        bool BuildPipelineStates(DXGI_FORMAT rtvFmt, DXGI_FORMAT dsvFmt);
        void BuildMeshes();
        void DrawOne(RenderContext& rc, EnDraw draw, const GlobalCB& base, PipelineState& pso, bool isCone, int instanceCount);

        RootSignature* m_rootSig = nullptr;
        PipelineState* m_psoBackdrop = nullptr;   // 背景（いちばん奥・深度を書かない）
        PipelineState* m_psoFloor = nullptr;      // 床（不透明・深度を書く）
        PipelineState* m_psoAdd = nullptr;        // 光るもの（加算・深度を書かない）
        VertexBuffer* m_quadVB = nullptr;
        IndexBuffer* m_quadIB = nullptr;
        VertexBuffer* m_coneVB = nullptr;
        IndexBuffer* m_coneIB = nullptr;
        int m_coneIndexCount = 0;
        ConstantBuffer* m_cb[DRAW_NUM] = {};      // 描くものごとの定数（1つのコマンドリストで続けて描くので分ける）
        DescriptorHeap m_descHeap[DRAW_NUM];
        std::unique_ptr<StructuredBuffer> m_beamSB;
        std::vector<Beam> m_beams;                // 最大本数ぶん（使わない所は明るさ0）
        int m_beamCount = 0;
        Settings m_settings;
        float m_time = 0.0f;
    };
}
