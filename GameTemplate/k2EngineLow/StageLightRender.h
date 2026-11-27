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
    // 暗い背景・床・奥の LED ウォールと、ムービングライトのビーム・レーザー・床に落ちる光の輪・灯体の光の玉、
    // 特効（紙吹雪・金テープ・火花）を描く。
    // ビームと特効は毎フレーム一覧を渡し直す（向き・色・明るさを曲に合わせて動かすため）。
    // ビーム・レーザー・光の輪・光の玉は同じ一覧から、特効の粒は発生源の一覧から GPU インスタンシングで描くので、
    // 本数・粒の数が増えてもドローコールは増えない。粒の動きは時刻から頂点シェーダーで求める（CPU で粒を持たない）。
    // RenderingEngine::SetStageLightObject で登録すると、PMX の直後・ブルームの前に描かれる（光がブルームでにじむ）。
    class StageLightRender
    {
    public:
        // ビームの種類（Beam::params.w）
        static constexpr float BEAM_KIND_CONE = 0.0f;   // 円錐の光の柱（ムービングライト）
        static constexpr float BEAM_KIND_LASER = 1.0f;  // 細い光の線（レーザー。画面上で数ピクセルの太さを保つ）

        // ビーム1本ぶん（シェーダーの Beam と同じ並び。64バイト）
        struct Beam
        {
            DirectX::XMFLOAT3 origin = { 0.0f, 0.0f, 0.0f };       // 灯体の位置
            float             length = 100.0f;                      // ビームの長さ
            DirectX::XMFLOAT3 direction = { 0.0f, -1.0f, 0.0f };    // 向き（長さ1）
            float             tanHalfAngle = 0.08f;                 // 広がり（半角の tan）
            DirectX::XMFLOAT4 color = { 1.0f, 1.0f, 1.0f, 1.0f };   // rgb: 色, a: 明るさ
            DirectX::XMFLOAT4 params = { 0.4f, 3.0f, 1.0f, 0.0f };  // x: 根元の太さ, y: 光の玉の大きさ, z: 光の輪の明るさの倍率, w: 種類（BEAM_KIND_*）
        };

        // 特効の種類（Emitter::params.x）
        static constexpr float EFFECT_CONFETTI = 0.0f;  // 紙吹雪（打ち上げて、ひらひら落ちる）
        static constexpr float EFFECT_TAPE = 1.0f;      // 金テープ（細長く、ゆっくり回りながら落ちる）
        static constexpr float EFFECT_SPARK = 2.0f;     // 火花（噴き上げて、重力で落ちる。出し続ける）
        static constexpr float EFFECT_SNOW = 3.0f;      // 雪（extent の箱の中を、上から下へゆっくり降り続ける。始まった時にはもう降っている）
                                                        //   params.z: 落ちる速さ, duration: 降らせ続ける秒数（過ぎたら新しく降らせず、降っている分は落ちきる）
        static constexpr float EFFECT_GLITTER = 5.0f;   // キラキラ（extent の箱の中に、現れて漂いながら瞬いて消える十字の光。params.z: 漂う速さ）
        static constexpr float EFFECT_TREE = 4.0f;      // イルミネーションの木（動かない光の粒を木の形に並べ、duration の間灯す）
                                                        //   position: 根元, extent.x: 枝の広がり, extent.y: 高さ, extent.z: 形（0: 落葉樹, 1: 円錐のツリー）
        static constexpr float EFFECT_SMOKE = 6.0f;     // 瘴気のもや（extent の箱の中から湧いて、ゆらゆら立ちのぼりながら広がって薄れる柔らかい粒）
                                                        //   params.z: 立ちのぼる速さ, duration: 湧かせ続ける秒数。position を毎フレーム動かすと、もやも一緒に動く

        static constexpr float EFFECT_FOG = 7.0f;       // 地面を這うスモーク（extent の箱の中に、床から上だけ見える大きな柔らかい粒がゆっくり流れて入れ替わる。
                                                        //   始まった時にはもう立ち込めている。params.z: 流れる速さ, launch.xyz: 流れる向き, duration: 立ち込めている秒数）
        static constexpr float EFFECT_FLAME = 8.0f;     // 炎の柱（extent の床から、炎の粒が勢いよく立ちのぼって細くなりながら消える。params.z: 立ちのぼる速さ, duration: 噴き出す秒数）
        static constexpr float EFFECT_FALL = 9.0f;      // 光の滝（extent の箱の上から、尾を引く光の粒が真下へ流れ落ち続ける。始まった時にはもう流れている。
                                                        //   params.z: 落ちる速さ, params.w: 粒の太さ, duration: 流し続ける秒数）
        static constexpr float EFFECT_MOON = 10.0f;     // 三日月（position に、カメラを向く三日月を1つ。params.w: 大きさ, duration: 出している秒数）

        static constexpr int PARTICLES_PER_EMITTER = 1024;  // 発生源1つあたりの粒の最大数
        static constexpr int MAX_EMITTERS = 32;             // 一度に出せる発生源の数

        // 特効の発生源1つぶん（シェーダーの Emitter と同じ並び。80バイト）
        struct Emitter
        {
            DirectX::XMFLOAT3 position = { 0.0f, 0.0f, 0.0f };     // 発生源の中心
            float             startTime = 0.0f;                     // 始まる時刻（SetTime と同じ時計の秒）
            DirectX::XMFLOAT3 extent = { 1.0f, 0.0f, 1.0f };       // 発生源の広がり（半分の大きさ）
            float             duration = 1.0f;                      // 出し続ける秒数（紙吹雪は打ち出す時間の幅）
            DirectX::XMFLOAT4 colorA = { 1.0f, 1.0f, 1.0f, 1.0f }; // rgb: 色1, a: 明るさ
            DirectX::XMFLOAT4 colorB = { 1.0f, 1.0f, 1.0f, 0.0f }; // rgb: 色2, a: 乱数の種
            DirectX::XMFLOAT4 params = { 0.0f, 512.0f, 60.0f, 0.6f };  // x: 種類（EFFECT_*）, y: 粒の数, z: 打ち出す速さ, w: 粒の大きさ
            DirectX::XMFLOAT4 launch = { 0.0f, 1.0f, 0.0f, 0.3f }; // xyz: 打ち出す向き（長さ1）, w: 向きのばらつき
        };

        // ステージ全体の見た目
        struct Settings
        {
            DirectX::XMFLOAT4 backdropTop = { 0.02f, 0.02f, 0.06f, 1.0f };     // 背景の上の色
            DirectX::XMFLOAT4 backdropBottom = { 0.0f, 0.0f, 0.0f, 1.0f };     // 背景の下の色
            bool  drawBackdrop = true;                                          // 背景を描くか。ライブ以外で特効の粒だけ使うときは消す
            DirectX::XMFLOAT4 floorRect = { -50.0f, -20.0f, 50.0f, 80.0f };   // 床の範囲 x0, z0, x1, z1
            float floorY = 0.0f;                                                // 床の高さ
            bool  drawFloor = true;                                             // 床（と前の縁の光）を描くか。ステージのモデルを置くときは消す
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
        // このフレームに出ている特効の発生源を渡す（MAX_EMITTERS を超えたぶんは捨てる）
        void SetEmitters(const std::vector<Emitter>& emitters);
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
        enum EnDraw { DRAW_BACKDROP, DRAW_FLOOR, DRAW_POOL, DRAW_BEAM, DRAW_HEAD, DRAW_WALL, DRAW_LASER, DRAW_PARTICLE, DRAW_NUM };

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
        std::unique_ptr<StructuredBuffer> m_emitterSB;
        std::vector<Emitter> m_emitters;          // MAX_EMITTERS ぶん（使う発生源を前に詰める）
        int m_emitterCount = 0;
        Settings m_settings;
        float m_time = 0.0f;
    };
}
