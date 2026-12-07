#pragma once
#include "Bloom.h"
#include "Light.h"
#include "LightingManager.h"
#include "IRender.h"
#include "Shadow.h"
#include "PMXRender.h"
#include "PenlightRender.h"
#include "StageLightRender.h"
#include "Flashlight.h"



namespace nsK2EngineLow {

	class RenderingEngine :public Noncopyable
	{
	public:
		//初期化。
		void Init();
		//描画処理の実行。
		void Execute(RenderContext& rc);
		// レンダリングオブジェクトを追加する関数
		void AddRenderObject(IRender* renderObject)
		{
			m_renderObjects.push_back(renderObject);
		}
		//ディレクションライトの設定。
		void SetDirectionalLight(Vector3 direction,Vector3 color)
		{
			m_light.SetDirectionLight(direction,color);
		}

		//環境光の設定。
		void SetAmbientLight(Vector3 ambient)
		{
			m_light.SetAmbient(ambient);
		}

		//ポイントライトの設定
		void SetPointLight(int num, Vector3 position, Vector3 color, float range)
		{
			m_light.SetPointLight(num, position, color, range);
		}

		//スポットライトの設定。
		void SetSpotLight(int num, Vector3 position, Vector3 color, float range, Vector3 direction, float angle)
		{
			m_light.SetSpotLight(num, position, color, range, direction, angle);
		}
		//半球ライトの設定。
		void SetHemLight(Vector3 groundColor, Vector3 skyColor, Vector3 groundNormal)
		{
			m_light.SetHemLight(groundColor, skyColor, groundNormal);
		}

		void SetLightCameraTarget(Vector3 target)
		{
			m_light.SetLightCameraTarget(target);
		}

		//屋内ボリュームの設定。箱の中だけベース光を弱める(シーン全体に効く)。
		void SetIndoorVolumes(const IndoorVolume* pVolumes, int count)
		{
			m_light.SetIndoorVolumes(pVolumes, count);
		}

		//屋内ボリュームの配列の取得。
		const IndoorVolume* GetIndoorVolumes() const
		{
			return m_light.GetIndoorVolumes();
		}

		//屋内ボリュームの数の取得。
		int GetIndoorVolumeCount() const
		{
			return m_light.GetIndoorVolumeCount();
		}

		RenderTarget& GetShadow()
		{
			return m_shadow.GetShadowTarget();
		}
		SceneLight& GetLight()
		{
			return m_light.GetLight();
		}

		Camera& GetLightCamera()
		{
			return m_light.GetLightCamera();
		}
		bool isResultFlag = false;//リザルト画面かどうか。
		bool isMotionBlurEnabled = true;//モーションブラーを適用するか（ホーム等で切りたい時にfalse）。

		// === PMX専用描画登録 ===
		void AddPMXObject(PMXRender* render) {
			m_pmxObjects.push_back(render);
		}
		// PMX専用描画登録解除
		void RemovePMXObject(PMXRender* obj);

		// === ペンライト（観客）描画登録 ===
		// PMX描画の直後・ブルーム前に描画される（発光がブルームに乗る）。nullptrで無効。
		void SetPenlightObject(PenlightRender* p) { m_penlight = p; }

		// === ステージ照明（背景・床・ビーム）描画登録 ===
		// PMX描画の直後・ペンライトの前・ブルーム前に描画される（光がブルームでにじむ）。nullptrで無効。
		void SetStageLightObject(StageLightRender* p) { m_stageLight = p; }
		void SetAtmosphere(StageLightRender* fog, float intensity)
		{
			m_atmosphereFog = fog;
			m_atmosphereIntensity = intensity;
		}

		// メインレンダリングターゲットを取得（PSO作成などに使用）
		RenderTarget& GetMainRenderTarget() {
			return m_mainRenderingTarget;
		}

		Flashlight& GetFlashlight() { return m_flashlight; }

		// 被写界深度（奥のぼけ）。ピントの距離より start 以上奥から ぼけ始め、さらに full 奥で最大になる（距離はカメラからのワールドの長さ）。
		// PMX が速度RTの z にカメラからの距離を書くので、PMX の物だけ距離が分かる（何も描かれていない所はいちばん奥とみなす）。
		// strength は最大のぼけの濃さ（0〜1）。enabled が false なら何もしない。毎フレーム設定してよい。
		void SetDepthOfField(bool enabled, float focus, float start, float full, float strength)
		{
			m_isDofEnabled = enabled;
			m_dofParams = { focus, start, full, strength };
		}

		// 3D画面の明るさを設定する。UIと文字には掛からない。
		void SetSceneBrightness(float brightness)
		{
			m_sceneBrightness = brightness;
		}

	private:
		void InitMainRenderTarget();
		void Init2DSprite();
		void InitFinalSprite();
		void InitMotionBlurSprite();
		void InitDepthOfField();
		void DepthOfFieldDraw(RenderContext& rc);
		//モデルの描画。
		void ModelDraw(RenderContext& rc);
		void SpriteFontDraw(RenderContext& rc);
		void CopyMainRenderTargetToFrameBuffer(RenderContext& rc);
		// PMX描画処理
		void PMXModelDraw(RenderContext& rc);
		// ステージ照明の描画処理（メインRTと速度RTへ描く）
		void StageLightDraw(RenderContext& rc, StageLightRender& stageLight);
		
		Light m_light;
		LightingManager m_lightingManager;
		Bloom m_bloom;
		Shadow m_shadow;
		
		RenderTarget m_mainRenderingTarget;
		RenderTarget m_2DRenderTarget;
		Sprite m_mainSprite;
		StageLightRender* m_atmosphereFog = nullptr;
		float m_atmosphereIntensity = 0.0f;
		float m_sceneBrightness = 1.0f;
		Sprite m_2DSprite;
		Sprite m_copyToframeBufferSprite;
			
		std::vector<IRender*> m_renderObjects;	// すべてのレンダリングオブジェクトを格納するリスト
		//// 追加
		std::vector<PMXRender*> m_pmxObjects;
		PenlightRender* m_penlight = nullptr; // 観客のペンライト（任意）
		StageLightRender* m_stageLight = nullptr; // ライブのステージ照明（任意）

		//モーションブラー用変数。
		// モーションブラー用ベロシティバッファ
		RenderTarget m_velocityRenderTarget;

		RenderTarget m_tempRenderTarget; // 作業用バッファ
		Sprite m_motionBlurSprite;       // ブラー描画用
		Sprite m_copySprite;             // 書き戻し用

		// 被写界深度（SetDepthOfField）
		bool m_isDofEnabled = false;
		Vector4 m_dofParams = { 50.0f, 10.0f, 80.0f, 1.0f };	// ピントの距離, ぼけ始める奥行き, 最大になる奥行き, 濃さ
		GaussianBlur m_dofBlur[2];       // メインの絵を、1/2 と 1/4 にぼかしたもの
		Sprite m_dofSprite;              // 距離に応じて、くっきりとぼけを混ぜる

		Flashlight m_flashlight;
	};
}

