#include "stdafx.h"
#include "WinningLiveScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/InputObserver.h"
#include <cmath>

namespace
{
	/*
	 * 踊らせるモデルとモーション。タイトルと同じモデルを使う。
	 * @todo ライブ用のモーションが決まったら差し替える。
	 */
	const char* sModelPath_ = "Assets/modelData/title/player.pmx";		//! 踊らせるモデル。
	const char* sMotionPath_ = "Assets/modelData/title/Rabbit_Hole.vmd";	//! 踊りのモーション。

	const DirectX::XMFLOAT3 vModelPosition_ = { 0.0f, 0.0f, 0.0f };	//! モデルを置く位置。
	const DirectX::XMFLOAT4 qModelRotation_ = { 0.0f, 0.0f, 0.0f, 1.0f };	//! モデルの向き(回さない＝カメラの方を向く)。
	const float fMotionFramePerSecond_ = 30.0f;	//! VMDのフレームの基準。秒へ直すのに使う。

	/*
	 * カメラは正面から全身を映す。踊りで手足が広がっても切れないよう、引きは大きめにとる。
	 * 寄り引きはモデルの背丈に対する倍率で決める(モデルを差し替えても同じ絵になるように)。
	 */
	const float fViewAngleDegree_ = 35.0f;		//! 画角(度)。
	const float fCameraBackRate_ = 2.0f;		//! カメラを後ろへ引く距離(モデルの背丈に対する倍率)。
	const float fCameraUpRate_ = 0.6f;			//! カメラの高さ(同上)。
	const float fCameraLookRate_ = 0.5f;		//! 注視点の高さ(同上。体の真ん中)。
	const float fModelDefaultHeight_ = 20.0f;	//! モデルを測れなかったときに使う背丈(MMDの単位)。
	const float fCameraNear_ = 0.1f;			//! カメラの手前の面。MMDの単位に合わせて本編より近くする。
	const float fCameraFar_ = 1000.0f;			//! カメラの奥の面。

	/* 文字。画面中央が原点で、上が +Y。文字は左上が基準。*/
	const Vector3 vTitleFontPos_ = { -900.0f, 440.0f, 0.0f };	//! 見出しの左上。
	const float fTitleFontScale_ = 1.2f;						//! 見出しの大きさ。
	const float fGuideTopY_ = -470.0f;							//! 操作ガイドの上端。
	const float fGuideFontScale_ = 0.75f;						//! 操作ガイドの大きさ。
	const Vector4 vTitleColor_ = { 1.0f, 0.85f, 0.3f, 1.0f };	//! 見出しの色(黄)。
	const Vector4 vGuideColor_ = { 0.85f, 0.85f, 0.85f, 1.0f };	//! 操作ガイドの色。

	const float fInputGuardTime_ = 0.4f;	//! 入力を受け付けるまでの猶予(秒)。


	/**
	 * @brief 頂点を走査して、モデルの背丈を測る。
	 * @param stModel 測るモデル。
	 * @return 背丈。頂点が取れなければ0。
	 */
	float MeasureModelHeight(const PMXModel& stModel)
	{
		if (stModel.vertices.empty())
			return 0.0f;

		float fMinY = stModel.vertices[0].pos[1];
		float fMaxY = fMinY;
		for (const PMXVertex& stVertex : stModel.vertices)
		{
			fMinY = (stVertex.pos[1] < fMinY) ? stVertex.pos[1] : fMinY;
			fMaxY = (stVertex.pos[1] > fMaxY) ? stVertex.pos[1] : fMaxY;
		}

		return fMaxY - fMinY;
	}
}

namespace nsApp
{
	namespace nsScene
	{
		WinningLiveScene::~WinningLiveScene()
		{
			/*
			 * ゲームを終えるときは、グラフィックス側が片付いてから各オブジェクトが壊される。
			 * そのときに共用のカメラや描画エンジンへ触ると、すでに無いものを触ることになるので何もしない。
			 */
			if (g_renderingEngine == nullptr)
				return;

			/* 描画エンジンに残さない。*/
			if (bIsRegistered_)
			{
				g_renderingEngine->RemovePMXObject(&stPmxRender_);
				bIsRegistered_ = false;
			}

			/* カメラを来たときの状態へ戻す。*/
			g_camera3D->SetPosition(vSavedCameraPosition_);
			g_camera3D->SetTarget(vSavedCameraTarget_);
			g_camera3D->SetViewAngle(fSavedViewAngle_);
			g_camera3D->SetNear(fSavedNear_);
			g_camera3D->SetFar(fSavedFar_);
			g_camera3D->Update();
		}


		bool WinningLiveScene::Start()
		{
			/* 書き換える前に、戻すためのカメラの値を控える。*/
			vSavedCameraPosition_ = g_camera3D->GetPosition();
			vSavedCameraTarget_ = g_camera3D->GetTarget();
			fSavedViewAngle_ = g_camera3D->GetViewAngle();
			fSavedNear_ = g_camera3D->GetNear();
			fSavedFar_ = g_camera3D->GetFar();

			/* 文字を用意する。*/
			stTitleFont_.SetPosition(vTitleFontPos_);
			stTitleFont_.SetScale(fTitleFontScale_);
			stTitleFont_.SetColor(vTitleColor_);
			stTitleFont_.SetisDrawShadow(true);
			stTitleFont_.SetText(L"WINNING LIVE");

			stGuideFont_.SetScale(fGuideFontScale_);
			stGuideFont_.SetColor(vGuideColor_);
			stGuideFont_.SetisDrawShadow(true);
			stGuideFont_.SetText(L"ENTER でタイトルへ");
			stGuideFont_.SetPosition(Vector3(-stGuideFont_.MeasureText().x * 0.5f, fGuideTopY_, 0.0f));

			/* 読み込めなくても画面は出す(文字だけになる)。*/
			bIsLoaded_ = LoadModel();
			if (!bIsLoaded_)
				return true;

			g_renderingEngine->AddPMXObject(&stPmxRender_);
			bIsRegistered_ = true;

			SetUpCamera();
			stMotionClock_.Start();
			return true;
		}


		void WinningLiveScene::Update()
		{
			/* 踊りを進める。最後まで踊ったらタイトルへ戻る。*/
			const bool bIsMotionEnd = bIsLoaded_ && UpdateMotion();

			/* リザルトで押した Enter で即抜けしないよう、少しの間は受け付けない。*/
			fInputGuardTimer_ += g_gameTime->GetFrameDeltaTime();
			const bool bIsSkip = (fInputGuardTimer_ >= fInputGuardTime_)
				&& nsData::InputObserver::Get().IsTrigger(nsData::EnAction::Confirm);

			if ((bIsMotionEnd || bIsSkip) && !bIsLeaving_ && pGameFlow_ != nullptr)
			{
				pGameFlow_->ChangeScene(EnSceneID::Title);
				bIsLeaving_ = true;
			}
		}


		void WinningLiveScene::Render(RenderContext& rc)
		{
			/* モデルは描画エンジンの専用パスが描く。ここでは文字だけを描く。*/
			stTitleFont_.Draw(rc);
			stGuideFont_.Draw(rc);
		}


		bool WinningLiveScene::LoadModel()
		{
			/* PMXを読み込む。頂点が1つも無ければ読めていない。*/
			stPmxLoader_.LoadFromFile(sModelPath_, stPmxModel_);
			if (stPmxModel_.vertices.empty())
			{
				DebugPrintW(L"[WinningLiveScene] PMXを読み込めなかった。パスを確認すること。\n");
				return false;
			}

			/* 描き込む先に合わせて初期化し、テクスチャを読み終えるまで進める。*/
			RenderTarget& stMainRenderTarget = g_renderingEngine->GetMainRenderTarget();
			if (!stPmxRender_.Init(stPmxModel_, stMainRenderTarget.GetColorBufferFormat(), stMainRenderTarget.GetDepthBufferFormat()))
			{
				DebugPrintW(L"[WinningLiveScene] PMXの描画の初期化に失敗した。\n");
				return false;
			}

			while (stPmxRender_.UpdateLoader()) {}

			/* 踊りのモーションを読み込む。無ければ立ち姿のまま、Enter で抜けるまで待つ。*/
			if (stVmdLoader_.Load(sMotionPath_))
			{
				stPmxRender_.AttachVMD(&stVmdLoader_);
				const float fEndFrame = stPmxRender_.GetVMDEndFrameDebug();
				fMotionEndSecond_ = (fEndFrame > 0.0f) ? (fEndFrame / fMotionFramePerSecond_) : 0.0f;
			}

			/* モーションにカメラを乗っ取らせない。踊るモデルは残像で溶けて見えるので、ブラーからも外す。*/
			stPmxRender_.SetEnableCameraVMD(false);
			stPmxRender_.SetMotionBlurEnable(false);
			stPmxRender_.SetAnimPlaySpeed(1.0f);
			stPmxRender_.SetRootTransform(vModelPosition_, qModelRotation_);
			stPmxRender_.ResetPhysics();

			/* カメラの寄り引きに使うので、背丈を測っておく。*/
			const float fHeight = MeasureModelHeight(stPmxModel_);
			fModelHeight_ = (fHeight > 0.0f) ? fHeight : fModelDefaultHeight_;
			return true;
		}


		void WinningLiveScene::SetUpCamera()
		{
			const Vector3 vLookAt = { vModelPosition_.x, vModelPosition_.y + fModelHeight_ * fCameraLookRate_, vModelPosition_.z };
			const Vector3 vEyePosition =
			{
				vModelPosition_.x,
				vModelPosition_.y + fModelHeight_ * fCameraUpRate_,
				vModelPosition_.z - fModelHeight_ * fCameraBackRate_
			};

			g_camera3D->SetTarget(vLookAt);
			g_camera3D->SetPosition(vEyePosition);
			g_camera3D->SetUp(Vector3::AxisY);
			g_camera3D->SetViewAngle(Math::DegToRad(fViewAngleDegree_));
			g_camera3D->SetNear(fCameraNear_);
			g_camera3D->SetFar(fCameraFar_);
			g_camera3D->Update();
		}


		bool WinningLiveScene::UpdateMotion()
		{
			/* 始めてからの実経過秒で踊りを合わせる(フレームの揺れでずれないように)。*/
			stMotionClock_.Stop();
			const float fElapsed = static_cast<float>(stMotionClock_.GetElapsed());

			/* モーションが無ければ終わらない(Enter で抜ける)。*/
			if (fMotionEndSecond_ <= 0.0f)
				return false;

			stPmxRender_.SyncToMusicTime(fminf(fElapsed, fMotionEndSecond_));
			return fElapsed >= fMotionEndSecond_;
		}
	}
}
