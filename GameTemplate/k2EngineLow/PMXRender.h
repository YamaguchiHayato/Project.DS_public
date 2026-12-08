#pragma once
#include <memory>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <DirectXMath.h>
#include "pmxLoader.h"
#include "Graphics/RenderContext.h"
#include "PMXPhysics.h"
#include "time/Stopwatch.h"

namespace nsK2EngineLow {

    class VMDAnimPlayer;
    class PMXPose;
    // GPUへ送る頂点構造体の定義をヘッダーに移動
    struct PMXVertexGPU {
        float    pos[3];      // 0
        float    normal[3];   // 12
        float    uv[2];       // 24
        uint16_t boneIdx[4];  // 32 (8 bytes)
        float    boneW[4];    // 40
    };
    class VertexBufferVRAM; // ★これを追加！
    class PMXRender
    {
    public:
        /// シーンライト（Light.h の SceneLight）をそのまま写す大きさ。PMXRender.cpp で sizeof を照合している
        static constexpr int SCENE_LIGHT_BYTES = 976;

        struct VSPerDraw {
            DirectX::XMFLOAT4X4 world;
            DirectX::XMFLOAT4X4 viewProj;
            DirectX::XMFLOAT4X4 oldWorldViewProj; // ★追加: 1フレ前の行列
            DirectX::XMFLOAT4 cameraPos;          // ★追加: xyz=カメラ世界座標(リム計算用), w=リム強度
            // シーンの光で照らすとき用（PMX_PS.hlsl の g_lightParams 以降と同じ並び）
            DirectX::XMFLOAT4 lightParams;        // x=1ならシーンの光で照らす, y=屋内ボリュームの倍率, z=明るさの倍率
            alignas(16) unsigned char sceneLight[SCENE_LIGHT_BYTES]; // SceneLight の写し（model.fx と同じ並び）
            DirectX::XMFLOAT4 rimParams;          // xyz=リムの色, w=リムの鋭さ（大きいほど細い）
            DirectX::XMFLOAT4 hazeColor;          // xyz=もやの色, w=もやの濃さ（0 でかからない）
            DirectX::XMFLOAT4 hazeParams;         // x=かかり始める距離, y=濃さが最大になる距離, z=かかり始める高さ, w=最大になる高さ
        };

        struct PSMaterial {
            DirectX::XMFLOAT4 diffuse;
            DirectX::XMFLOAT4 filterParams; // ★追加: g_filterParams
            DirectX::XMFLOAT4 tintParams = { 0.0f, 0.0f, 0.0f, 0.0f }; // x=1 ならテクスチャを明るさだけにしてから色を掛ける（SetMaterialColor の useLuminance）、y=1 なら加算の段、z=1 ならリムライトを掛けない（目）
            // 画面の映像（SetMaterialScreen）。PMX_PS.hlsl の g_screen* と同じ並び
            DirectX::XMFLOAT4 screenParams = { 0.0f, 0.0f, 1.0f, 10.0f };   // x=模様（SCREEN_*。0 で使わない）, y=時刻（秒）, z=速さ, w=模様の大きさ（ワールドの単位）
            DirectX::XMFLOAT4 screenCenter = { 0.0f, 0.0f, 0.0f, 1.0f };    // xyz=模様の中心（ワールド）, w=色の数（1〜4）
            DirectX::XMFLOAT4 screenUv = { 0.5f, 0.5f, 0.0f, 0.0f };        // xy=板1枚の真ん中の UV（板ごとに色を変える模様で、どの板かを見分けるのに使う）
            DirectX::XMFLOAT4 screenColors[4] = {};                         // 模様の色
        };

        // 画面の映像の模様（MaterialScreen::pattern）
        static constexpr float SCREEN_NONE = 0.0f;      // 使わない（テクスチャのまま）
        static constexpr float SCREEN_TILES = 1.0f;     // 板ごとに色を塗り分け、拍ごとに色を送る（LED パネルを並べた画面）
        static constexpr float SCREEN_STARS = 2.0f;     // 背景の色に、瞬く星を散らす
        static constexpr float SCREEN_RADIAL = 3.0f;    // 中心から放射状に回る光の筋と、広がる輪

        // 材質に流す画面の映像（手続きで描く模様。テクスチャの明るさ（LED の粒）に掛ける）
        struct MaterialScreen {
            float pattern = SCREEN_NONE;                        // 模様（SCREEN_*）
            DirectX::XMFLOAT4 colors[4] = {};                   // 色
            int colorCount = 1;                                 // 色の数（1〜4）
            float speed = 1.0f;                                 // 速さ（タイルは1秒に何回色を送るか、放射は回る速さ）
            float scale = 10.0f;                                // 模様の大きさ（ワールドの単位。星の間隔・光の輪の間隔）
            DirectX::XMFLOAT3 center = { 0.0f, 0.0f, 0.0f };    // 模様の中心（ワールド）
            DirectX::XMFLOAT2 uvCenter = { 0.5f, 0.5f };        // 板1枚の真ん中の UV
        };

        struct MatGPU {
            PSMaterial psData{};
            int indexStart = 0;
            int indexCount = 0;
            Texture* albedo = nullptr;
            Texture* sphere = nullptr;
            Texture* toon = nullptr;

            ConstantBuffer* psCB = nullptr;
            DescriptorHeap* descHeap = nullptr;

            // ★★★ 奥義1：判定キャッシュ ★★★
            bool isBody = false;             // "Body" か？
            bool isSpot = false;             // "Spot" か？
            bool isScreen = false; // ★追加
            bool isLightObject = false;      // 光るオブジェクトか？
            bool isTransparentLight = false; // 加算合成で描画する透明な光か？
            bool isEye = false;              // 目の材質か？（リムライトを掛けない。瞳が白く光って色が消えるため）
            float baseEmission = 0.0f;       // 発光の基本パワー（CIRCLEなら0.1、Spotなら8.0 など）
        };

    public:
        PMXRender() = default;
        ~PMXRender() { Destroy(); }

        bool Init(const PMXModel& model, DXGI_FORMAT rtvFmt, DXGI_FORMAT dsvFmt);

        // ★追加: 毎フレーム少しずつロードを進める関数
    // 戻り値: trueならロード継続中、falseならロード完了
        bool UpdateLoader();

        // ★追加: ロード中かどうか
        bool IsLoading() const { return m_isLoading; }

        // 次のUpdateLoader呼び出しが「物理初期化（重い）」になるか。
        // 呼び出し側はこれを見て物理初期化を1体/フレームに間引くと、
        // 複数モデルロード時にフレームが止まらない。
        bool IsPendingPhysicsInit() const {
            return m_isLoading && m_model
                && m_currentTextureIndex >= (int)m_model->materials.size()
                && m_physicsEnabled && !m_physics;
        }

        // =============================================================
        // ★テクスチャの先読み（ワーカースレッドから呼べる。ファイルI/Oのみ）
        //   モデルが参照する .dds を裏スレッドでメモリへ読み込んでおくと、
        //   UpdateLoader はディスクを読まずに「メモリ→GPU転送」だけになり、
        //   ロード中のメインスレッド停止（サークルが止まる原因）が大幅に減る。
        //   .dds 以外（tga等）はメモリロード非対応なので従来どおりファイルから読む。
        // =============================================================
        static void PreloadTextureBlobs(const PMXModel& model);

        // 先読みバッファの後始末（ロード完了時に呼ぶ。未消費分のメモリを解放）
        static void ClearTextureBlobCache();

        // =============================================================
        // ★CPUアニメーション更新（毎フレーム・Drawの前に呼ぶ）
        //   VMD再生・ボーン行列・IK・物理・モーフ計算などCPU処理だけを行う。
        //   GPUへの転送は一切しないため、複数モデルを【並列に】呼び出してよい
        //   （RenderingEngineが全PMXオブジェクトを並列更新する。モデル数が
        //     増えてもワーカースレッドに分散されFPSが落ちにくい）。
        //   呼び忘れても Draw が内部で1回だけ呼ぶので互換性は保たれる。
        // 【並列実行の前提】PMXModel/VMDLoaderをPMXRender間で共有しないこと
        //   （このプロジェクトはスロットごとに専用インスタンスなので満たしている）
        // =============================================================
        void UpdateAnimation();

        // 描画（GPU転送＋描画コマンド発行。必ずメインスレッドから呼ぶこと）
        void Draw(RenderContext& rc);
        void Destroy();

        /// VMD をアタッチ / デタッチ
        void AttachVMD(class VMDLoader* vmd);

        void SetRootTransform(const DirectX::XMFLOAT3& pos,
            const DirectX::XMFLOAT4& rot);

        /// ルートの位置・回転に、大きさの倍率も付けて置く（MMD の単位をゲームの単位へ合わせるとき）
        void SetRootTransform(const DirectX::XMFLOAT3& pos,
            const DirectX::XMFLOAT4& rot, float scale);

        /// <summary>
        /// 外で作った姿勢（PMXPose）で描く。VMD より優先される。nullptr で解除。
        /// 姿勢は描画（UpdateAnimation）より前に、メインスレッドで書き換えておくこと。
        /// pose は同じ PMXModel から作ったもので、このレンダーより長く生きていること。
        /// </summary>
        void SetPose(const PMXPose* pose) { m_pose = pose; m_staticPoseUploaded = false; }

        /// <summary>
        /// のスキニング結果を固定し、以降の UpdateAnimation を飛ばす。
        /// </summary>
        void FreezeStaticPose()
        {
            m_pose = nullptr;
            m_animPlayer.reset();
            m_physicsEnabled = false;
            m_staticPoseUploaded = true;
        }

        
        void UpdateAnimationForced()
        {
            m_cpuUpdated = false;
            UpdateAnimation();
        }

        /// <summary>
        /// シーンの光（方向光・環境光・半球光・点光源・スポットライト・屋内ボリューム）で照らすか。
        /// 既定は false（従来どおり光を受けず、テクスチャの色のまま描く）。
        /// 通常のモデル（tkm）と並べて描くもの（一人称の腕など）は true にすると明るさがそろう。
        /// boost は明るさの倍率。
        /// </summary>
        void SetSceneLighting(bool enable, float boost = 1.0f) { m_sceneLighting = enable; m_lightBoost = boost; }

        /// <summary>
        /// ボーンの番号を名前（UTF-8。日本語名）で探す。見つからなければ -1。
        /// </summary>
        int FindBoneIndex(const std::string& utf8Name) const;

        /// <summary>
        /// 直近の UpdateAnimation で求めた、ボーンのワールド位置（ルートの位置・回転・倍率込み）。
        /// まだ一度も姿勢を求めていない（読み込み直後や物理のウォームアップ中）なら false。
        /// 描画（UpdateAnimation）と同時に呼ばないこと。ゲームオブジェクトの Update から読むぶんには安全。
        /// 値は前のフレームの描画で求めたものなので、1 フレーム遅れる。
        /// </summary>
        bool GetBoneWorldPosition(int boneIndex, DirectX::XMFLOAT3& outPosition) const;

        // カメラVMDの有効/無効を切り替える関数
        void SetEnableCameraVMD(bool enable) { m_enableCameraVMD = enable; }

        // IK（足IKなど）を解くかどうか。false にすると、VMD の IK 設定に関係なく
        // すべての IK を解かず、VMD の回転(FK)だけで姿勢を作る。「IK OFF」で作られたモーション用。
        void SetIKEnabled(bool enable) { m_ikEnabled = enable; }

        // 名前が一致する材質を描かない（テクスチャが無くて白い板になる材質などを隠す）。空で全部描く。
        void SetHiddenMaterials(const std::vector<std::string>& names) { m_hiddenMaterials = names; }
        bool IsMaterialHidden(const std::string& name) const {
            for (const auto& n : m_hiddenMaterials) if (n == name) return true;
            return false;
        }

        // 名前が一致する材質の色に掛ける倍率（rgb: 色の倍率, a: 不透明度の倍率）。毎フレーム書き換えてよい。
        // ステージのイルミネーションの色を曲に合わせて変える（白→オレンジ）のに使う。
        // useLuminance が true なら、テクスチャを明るさだけ（白黒）にしてから掛ける。
        // テクスチャの色と遠い色（オレンジの電球をピンクに、など）は、そのまま掛けても出ないので、こちらを使う。
        void SetMaterialColor(const std::string& name, const DirectX::XMFLOAT4& mul, bool useLuminance = false) {
            for (auto& e : m_materialColors) if (e.name == name) { e.mul = mul; e.useLuminance = useLuminance; return; }
            m_materialColors.push_back({ name, mul, useLuminance });
        }

        // 名前が一致する材質に、画面の映像（手続きの模様）を流す。pattern が SCREEN_NONE なら外す。毎フレーム書き換えてよい。
        // 色は SetMaterialColor の倍率にさらに掛かる（模様の色をそのまま出すときは、倍率を白にする）。
        void SetMaterialScreen(const std::string& name, const MaterialScreen& screen) {
            for (auto& e : m_materialScreens) if (e.name == name) { e.screen = screen; return; }
            m_materialScreens.push_back({ name, screen });
        }
        // 画面の映像を動かす時刻（秒）
        void SetScreenTime(float time) { m_screenTime = time; }

        // 腕の基準姿勢の補正（AttachVMD のあとに呼ぶ）。motionArmAngleDeg はモーションが前提にする腕の角度
        // （水平から下へ何度。T ポーズ用なら 0）。A ポーズのモデルに T ポーズ用のモーションを流すとき用。
        void SetArmRestCorrection(float motionArmAngleDeg);

        // センター・グルーブの上下の動きの倍率（AttachVMD のあとに呼ぶ）。脚が短いモデルで足が床に埋まるのを防ぐ。
        void SetCenterHeightScale(float scale);

        // ★追加: 外部から明るさとボケを設定する関数
        void SetFilter(float brightness, float blur) {
            m_currentFilter = { brightness, blur, 0.0f, 0.0f };
        }

        void SetAnimPlaySpeed(float speed);

        /// 物理演算の状態をリセットする（リトライ時などに呼ぶ）
        void ResetPhysics() { m_physicsReset = true; m_physicsWarmupRemain = PHYSICS_WARMUP_STEPS; }

        /// 物理演算の有効/無効を設定する（後列キャラはオフにして軽量化）
        void SetPhysicsEnabled(bool enable) { m_physicsEnabled = enable; }

        /// リムライトの強さを設定する（0で無効）。キャラは1.0、ステージ/地面は0にする想定。
        void SetRimStrength(float s) { m_rimStrength = s; }

        /// リムライトの色と鋭さを設定する。既定は白・5（細い縁）。逆光のシルエットで太く光らせるときは鋭さを下げる。
        void SetRimLook(const DirectX::XMFLOAT3& color, float power) { m_rimParams = { color.x, color.y, color.z, power }; }

        /**
         * もや（空気に光が回った感じ）を設定する。遠くて高い所ほど、もやの色に寄る。
         * colorAmount: xyz=色, w=濃さ（0 でかからない。既定）
         * params: x=かかり始める距離, y=濃さが最大になる距離, z=かかり始める高さ, w=最大になる高さ（z>=w なら高さで変えない）
         */
        void SetHaze(const DirectX::XMFLOAT4& colorAmount, const DirectX::XMFLOAT4& params) { m_hazeColor = colorAmount; m_hazeParams = params; }

        /// 音楽経過時間（秒）でVMDフレームを同期する（VMDは30fps基準）
        void SyncToMusicTime(float musicTimeSec);

        /// デバッグ用：現在のVMDフレームと終端フレームを取得（VMDが無ければ-1）
        float GetVMDCurrentFrameDebug() const;
        float GetVMDEndFrameDebug() const;

    private:
        bool BuildRootSignature();
        bool BuildPipelineState(DXGI_FORMAT rtvFmt, DXGI_FORMAT dsvFmt);
        bool BuildBuffers(const PMXModel& model);
        bool BuildTextures(const PMXModel& model);

        /// 1フレーム分のボーン行列を更新して StructuredBuffer に流す
        void UpdateBoneMatrices();

        /// 付与親ボーンの影響を currentRotation／currentPosition に反映
        void ApplyGrant();

        /// currentRotation/currentPosition + offset からグローバル行列を構築
        void BuildGlobals(std::vector<DirectX::XMMATRIX>& globals) const;

        /// PMX の簡易 IK 解決（ひじ・ひざなど）
        void SolveIK(std::vector<DirectX::XMMATRIX>& globals, const std::unordered_map<std::string, bool>& ikStates);

        /// PMX の BoneMorph を current* に加算
        /// （重みは PMXModel::activeMorphWeights を参照）
        void ApplyMorphs();

        /// globals × inverseBindPose からスキニング用行列を作成し GPU にアップロード
        void UploadSkinMatrices(const std::vector<DirectX::XMMATRIX>& globals);

        static void EnsureFallbackTextures();



    private:
        const PMXModel* m_model = nullptr;
        bool m_validModel = false; // Initが空モデルで失敗した場合 false。Drawをスキップしてクラッシュを防ぐ

        // RootSignature / PSO は全PMXRenderで完全に同一（同じシェーダー・頂点レイアウト・出力フォーマット）。
        // インスタンスごとに生成するとPSO生成（DX12最重量級）とシェーダーCSO読込が11回走りロードが重くなるため、
        // static にして「最初の1体だけ生成→全員で共有」する。生成済みなら以降はスキップ。
        static RootSignature* s_rootSig;
        static PipelineState* s_pso;
        static PipelineState* s_psoAdd; // 光るポリゴン専用（加算合成）

        // 同一パスのテクスチャを使い回すためのキャッシュ（9体同一モデルで全テクスチャを9回ロードするのを防ぐ）
        static std::unordered_map<std::wstring, Texture*> s_textureCache;

        // ★テクスチャ先読みバッファ（パス→DDSファイルの生バイト列）。
        //   ワーカースレッドが書き、メインスレッド(UpdateLoader)が消費するためミューテックスで守る。
        static std::unordered_map<std::wstring, std::vector<char>> s_textureBlobCache;
        static std::mutex s_textureBlobMutex;

        VertexBuffer* m_vb = nullptr;
        VertexBufferVRAM* m_vbVRAM = nullptr; // [RHYTHM_GAME_MOD] ステージなどの静的モデル用
        IndexBuffer* m_ib = nullptr;
        ConstantBuffer* m_vsCB = nullptr;
        //ConstantBuffer* m_psCB = nullptr;

        std::vector<MatGPU> m_matGpu;

        std::vector<DirectX::XMFLOAT4X4> m_boneMatrices;
        bool m_hasSkinMatrices = false;        // m_boneMatrices を一度でも姿勢から求めたか（GetBoneWorldPosition 用）
        std::unique_ptr<StructuredBuffer> m_boneMatrixSB;

        std::unique_ptr<VMDAnimPlayer> m_animPlayer;

        static std::unique_ptr<Texture> s_fallbackAlbedo;

        DirectX::XMFLOAT3 m_rootPos = { 0,0,0 };
        DirectX::XMFLOAT4 m_rootRot = { 0,0,0,1 };
        float m_rootScale = 1.0f;              // ルートの大きさの倍率

        const PMXPose* m_pose = nullptr;       // 外で作った姿勢（SetPose）。あれば VMD の代わりに使う
        bool m_sceneLighting = false;          // シーンの光で照らすか（SetSceneLighting）
        std::vector<std::string> m_hiddenMaterials; // 描かない材質の名前（SetHiddenMaterials）
        struct MaterialColor {
            std::string name;                   // 材質の名前
            DirectX::XMFLOAT4 mul;              // 色の倍率
            bool useLuminance = false;          // テクスチャを明るさだけにしてから掛けるか
        };
        std::vector<MaterialColor> m_materialColors; // 材質の色の倍率（SetMaterialColor）
        struct NamedScreen {
            std::string name;                   // 材質の名前
            MaterialScreen screen;              // 流す模様
        };
        std::vector<NamedScreen> m_materialScreens; // 材質に流す画面の映像（SetMaterialScreen）
        float m_screenTime = 0.0f;             // 画面の映像を動かす時刻（SetScreenTime）
        void ApplyScreen(const std::string& name, PSMaterial& data) const; // 材質の名前に合う画面の映像を、送る定数に入れる
        float m_lightBoost = 1.0f;             // シーンの光で照らすときの明るさの倍率

    private:
        // ★追加: モーフ計算用の「変形前の初期状態」を保持する配列
    // BuildBuffers で作成した PMXVertexGPU をコピーして持っておく
        std::vector<PMXVertexGPU> m_originalVerticesGPU;

        // ★追加: モーフ更新関数
        void UpdateVertices();

        // ★追加: 再帰的にモーフを適用するためのヘルパー（グループモーフ用）
        void ApplyMorphInternal(const PMXMorph& morph, float weight, std::vector<PMXVertexGPU>& destVerts);

        // ★追加: マテリアルモーフ（照明）の更新用関数
        void UpdateMaterialMorphs();
        void ApplyMaterialMorphInternal(const nsK2EngineLow::PMXMorph& morph, float weight, std::vector<DirectX::XMFLOAT4>& mulD, std::vector<DirectX::XMFLOAT4>& addD);

    private:
        std::unique_ptr<PMXPhysics> m_physics; // 追加

    private:
        static constexpr int PHYSICS_WARMUP_STEPS = 120; // 総ウォームアップステップ数
        static constexpr int PHYSICS_WARMUP_PER_FRAME = 10; // 1フレームあたりの上限
        bool m_physicsReset = true;
        int  m_physicsWarmupRemain = PHYSICS_WARMUP_STEPS;
        bool m_physicsEnabled = true; // false にすると物理演算をスキップ

        float m_rimStrength = 1.0f; // リムライトの強さ（キャラ=1.0, ステージ/地面=0に設定）
        DirectX::XMFLOAT4 m_rimParams = { 1.0f, 1.0f, 1.0f, 5.0f };	// リムの色(xyz)と鋭さ(w)。
        DirectX::XMFLOAT4 m_hazeColor = { 0.0f, 0.0f, 0.0f, 0.0f };	// もやの色(xyz)と濃さ(w)。
        DirectX::XMFLOAT4 m_hazeParams = { 0.0f, 1.0f, 0.0f, 0.0f };	// もやのかかり始め・最大の距離と高さ。

        bool m_enableCameraVMD = true; // デフォルトは有効
        bool m_ikEnabled = true;       // IK を解くか（false で FK のみ）
        // ★追加: 現在のフィルター設定を保存する変数 (初期値: 明るさ1.0, ボケ0.0)
        DirectX::XMFLOAT4 m_currentFilter = { 1.0f, 0.0f, 0.0f, 0.0f };

        private:
            // 作業用変数
            bool m_isLoading = false;
            int  m_currentTextureIndex = 0; // 今何枚目を読んでいるか

    private:
        // モーションブラー用
        DirectX::XMFLOAT4X4 m_prevWorldViewProj; // 前回の行列
        bool m_isFirstFrame = true;              // 初回判定
        // モーションブラーをかけるかどうか (1.0 = ON, 0.0 = OFF)
        float m_motionBlurMaskVal = 1.0f; // デフォルトはON
        public:
        // この関数で OFF にできる
        void SetMotionBlurEnable(bool enable) {
             m_motionBlurMaskVal = enable ? 1.0f : 0.0f;
        }
        private:
        // ★追加: モーフのキャッシュと更新フラグ
        std::unordered_map<std::wstring, float> m_prevMorphWeights;
        bool m_forceMorphUpdate = true; // 初回は必ず初期化(転送)させるためのフラグ

    private:
        // =============================================================
        // ★パフォーマンス改善用のメンバ群
        //   ・毎フレームのヒープ確保をなくすためのスクラッチバッファ
        //   ・「CPU計算(UpdateAnimation) → GPU転送(Draw)」分離用のダーティフラグ
        // =============================================================
        bool m_cpuUpdated = false;               // このフレームのUpdateAnimation実行済みフラグ（Drawの互換フォールバック用）
        // スキニング行列の残り転送回数。
        // ★StructuredBufferはダブルバッファ（描画コマンドが1フレーム遅れて実行されるため）で、
        //   Updateは「現在のバックバッファ側」にしか書き込まない。1回だけ転送すると
        //   もう片面が初期値のままになり、静的モデルが偶数/奇数フレームで交互に
        //   正しい姿勢とTポーズを行き来してチカチカする。必ず両面（2回）転送すること。
        int m_skinDirtyFrames = 0;
        bool m_staticPoseUploaded = false;       // 静的モデル（VMDなし・物理なし）のポーズ転送済みフラグ。以降の更新を丸ごとスキップ

        std::vector<DirectX::XMMATRIX> m_globalsScratch;      // ボーングローバル行列の作業領域（毎フレームのvector確保を回避）
        std::vector<DirectX::XMFLOAT4> m_matMulScratch;       // マテリアルモーフ乗算の作業領域
        std::vector<DirectX::XMFLOAT4> m_matAddScratch;       // マテリアルモーフ加算の作業領域

        // 頂点モーフの部分更新用。
        // モーフが動く頂点は顔まわりなど全体のごく一部なので、影響頂点だけを
        // 復元・再計算し、GPUへも[min,max]の範囲だけ転送する。
        std::vector<PMXVertexGPU> m_morphVertScratch;         // 現在の頂点状態（初期状態のコピーを保持し、影響頂点のみ書き換える）
        std::vector<uint32_t> m_morphAffectedVerts;           // 全モーフが影響する頂点インデックス（重複なし・昇順）
        bool m_morphLookupBuilt = false;                      // 上記と名前マップの構築済みフラグ
        uint32_t m_morphMinVert = 0;                          // 影響範囲の最小頂点番号
        uint32_t m_morphMaxVert = 0;                          // 影響範囲の最大頂点番号
        bool m_vbDirty = false;                               // 頂点バッファの部分転送が必要か
        std::unordered_map<std::wstring, int> m_morphIndexByName; // モーフ名→インデックス（毎フレームの線形探索を回避）

        // カメラVMDの評価結果（UpdateAnimationで計算し、Drawでg_camera3Dへ適用する。
        // g_camera3Dはグローバルなので並列実行中に触ってはいけない）
        bool m_hasPendingCamera = false;
        DirectX::XMFLOAT3 m_pendingCamEye = { 0, 0, 0 };
        DirectX::XMFLOAT3 m_pendingCamFocus = { 0, 0, 0 };
        DirectX::XMFLOAT3 m_pendingCamUp = { 0, 1, 0 };

        // モーフ関連の参照テーブルを構築する（初回のみ）
        void BuildMorphLookups();
        // モーフが影響する頂点をmorphから再帰的に集める（グループモーフ対応）
        void CollectMorphVertices(const PMXMorph& morph, int depth);
    };
}
