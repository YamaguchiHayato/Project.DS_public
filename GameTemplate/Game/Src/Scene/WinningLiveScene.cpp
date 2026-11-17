#include "stdafx.h"
#include "WinningLiveScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/InputObserver.h"
#include <cmath>
#include <unordered_map>

namespace
{
	/*
	 * カメラは正面から全員を映す。踊りで手足が広がっても切れないよう、引きは大きめにとる。
	 * 寄り引きは踊り手の背丈と、全員が立つ範囲から決める(人数や並びを変えても全員が入るように)。
	 * 1人のときは、背丈に対する倍率(下の Rate)だけで決まる。
	 */
	const float fViewAngleDegree_ = 35.0f;		//! 画角(度)。
	const float fScreenAspect_ = 16.0f / 9.0f;	//! 画面の横縦比。横に何人入るかを求めるのに使う。
	const float fCameraBackRate_ = 2.0f;		//! カメラを後ろへ引く最小の距離(背丈に対する倍率)。
	const float fCameraUpRate_ = 0.6f;			//! カメラの高さ(同上)。
	const float fCameraLookRate_ = 0.42f;		//! 注視点の高さ(同上。体の真ん中より少し下。手前の客席のペンライトも画面に入るように)。
	const float fSideMarginRate_ = 0.5f;		//! 両端の人の外側に空ける幅(同上)。
	const float fLookDepthRate_ = 0.3f;			//! 注視点を、前の列から後ろの列へどれだけ寄せるか(並びの奥行きに対する割合)。
	const float fLiftPerDepthRate_ = 0.35f;		//! 並びの奥行きぶんだけカメラを持ち上げる割合。後ろの人が前の人に隠れないように。
	const float fCameraNear_ = 0.1f;			//! カメラの手前の面。MMDの単位に合わせて本編より近くする。
	const float fCameraFar_ = 1000.0f;			//! カメラの奥の面。

	/*
	 * 曲。波形の番号は、ファイルごとに 900 番から順に割り当てる。
	 * 波形の置き場(WaveFileBank)は同じ番号へ別のファイルを入れ直せないので、ファイルが変わったら番号を変える。
	 */
	const int iMusicWaveNumberBase_ = 900;		//! 曲に使う波形の番号の始まり。
	const int iMusicWaveNumberMax_ = 999;		//! 曲に使う波形の番号の終わり(波形の置き場の上限の手前)。
	const float fMusicRewindSecond_ = 0.25f;	//! 曲の時刻がこれ以上戻ったら、終わり際に0へ戻ったものとみなす。

	/* 文字。画面中央が原点で、上が +Y。文字は左上が基準。*/
	const Vector3 vTitleFontPos_ = { -900.0f, 440.0f, 0.0f };	//! 見出しの左上。
	const float fTitleFontScale_ = 1.2f;						//! 見出しの大きさ。
	const float fGuideTopY_ = -470.0f;							//! 操作ガイドの上端。
	const float fGuideFontScale_ = 0.75f;						//! 操作ガイドの大きさ。
	const float fLoadingTopY_ = 20.0f;							//! 読み込み中の表示の上端。
	const float fLoadingFontScale_ = 1.0f;						//! 読み込み中の表示の大きさ。
	const Vector4 vTitleColor_ = { 1.0f, 0.85f, 0.3f, 1.0f };	//! 見出しの色(黄)。
	const Vector4 vGuideColor_ = { 0.85f, 0.85f, 0.85f, 1.0f };	//! 操作ガイドと読み込み中の表示の色。

	const float fInputGuardTime_ = 0.4f;	//! 入力を受け付けるまでの猶予(秒)。

	/**
	 * @brief 曲のファイルに波形の番号を割り当てる。同じファイルには同じ番号を返す。
	 * @param sPath 曲のファイル。
	 * @return 番号。使い切ったら -1。
	 */
	int FindMusicWaveNumber(const std::string& sPath)
	{
		/* 一度登録した波形は消せないので、ゲームを起動している間ずっと覚えておく。*/
		static std::unordered_map<std::string, int> mapNumber;
		const auto itFound = mapNumber.find(sPath);
		if (itFound != mapNumber.end())
			return itFound->second;

		const int iNumber = iMusicWaveNumberBase_ + static_cast<int>(mapNumber.size());
		if (iNumber > iMusicWaveNumberMax_)
			return -1;

		mapNumber[sPath] = iNumber;
		return iNumber;
	}

	/**
	 * @brief 文字を画面の横中央に置く。
	 * @param stFont 位置を決める文字。文字と大きさを入れてから呼ぶこと。
	 * @param fPositionY 縦の位置。
	 */
	void SetCenterPosition(FontRender& stFont, float fPositionY)
	{
		stFont.SetPosition(Vector3(-stFont.MeasureText().x * 0.5f, fPositionY, 0.0f));
	}
}

namespace nsApp
{
	namespace nsScene
	{
		WinningLiveScene::~WinningLiveScene()
		{
			/* 曲を読んでいる途中で抜けたら、読み終わるのを待つ(波形の置き場を書きかけのまま残さない)。*/
			if (stMusicLoadThread_.joinable())
				stMusicLoadThread_.join();

			/*
			 * ゲームを終えるときは、グラフィックス側が片付いてから各オブジェクトが壊される。
			 * そのときに共用のカメラやゲームオブジェクトへ触ると、すでに無いものを触ることになるので何もしない。
			 * 踊り手は LiveDancerLineup が自分で片付ける。
			 */
			if (g_renderingEngine == nullptr)
				return;

			/* 曲を止めて片付ける。*/
			if (pMusic_ != nullptr)
			{
				DeleteGO(pMusic_);
				pMusic_ = nullptr;
			}

			/* カメラを来たときの状態へ戻す。*/
			g_camera3D->SetPosition(vSavedCameraPosition_);
			g_camera3D->SetTarget(vSavedCameraTarget_);
			g_camera3D->SetUp(vSavedCameraUp_);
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
			vSavedCameraUp_ = g_camera3D->GetUp();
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
			SetCenterPosition(stGuideFont_, fGuideTopY_);

			stLoadingFont_.SetScale(fLoadingFontScale_);
			stLoadingFont_.SetColor(vGuideColor_);
			stLoadingFont_.SetisDrawShadow(true);

			/* 設定を読み直し、踊り手と曲の読み込みを裏で始める。読み込みの間もフレームは止めない。*/
			stStatus_ = nsData::WinningLiveTable::Load();
			stLightStatus_ = nsData::LiveLightTable::Load();
			stLineup_.Begin(stStatus_);

			/* カメラのモーションは小さい(キーだけ)ので、ここで読み切る。*/
			if (!stStatus_.sCameraMotionPath_.empty())
			{
				const float fCameraFps = (stStatus_.fCameraMotionFps_ > 0.0f) ? stStatus_.fCameraMotionFps_ : stStatus_.fDefaultMotionFps_;
				stCameraMotion_.Load(stStatus_.sCameraMotionPath_, fCameraFps);
			}
			BeginLoadMusic();
			return true;
		}


		void WinningLiveScene::Update()
		{
			/* 読み込みが終わるまでは読み込みを進め、終わったら踊りを進める。最後まで踊ったらタイトルへ戻る。*/
			bool bIsLiveEnd = false;
			if (!bIsLiveStarted_)
				UpdateLoading();
			else
				bIsLiveEnd = UpdateLive();
			/* リザルトで押した Enter で即抜けしないよう、少しの間は受け付けない。読み込み中でも抜けられる。*/
			fInputGuardTimer_ += g_gameTime->GetFrameDeltaTime();
			const bool bIsSkip = (fInputGuardTimer_ >= fInputGuardTime_)
				&& nsData::InputObserver::Get().IsTrigger(nsData::EnAction::Confirm);

			if ((bIsLiveEnd || bIsSkip) && !bIsLeaving_ && pGameFlow_ != nullptr)
			{
				pGameFlow_->ChangeScene(EnSceneID::Title);
				bIsLeaving_ = true;
			}
		}


		void WinningLiveScene::Render(RenderContext& rc)
		{
			/* 踊り手は描画エンジンの専用パスが描く。ここでは文字だけを描く。*/
			stTitleFont_.Draw(rc);
			stGuideFont_.Draw(rc);
			if (!bIsLiveStarted_)
				stLoadingFont_.Draw(rc);
		}


		void WinningLiveScene::BeginLoadMusic()
		{
			/* 曲が無ければ、読み終えたことにして踊りだけで進める。*/
			const std::string sPath = stStatus_.sMusicPath_;
			iMusicWaveNumber_ = sPath.empty() ? -1 : FindMusicWaveNumber(sPath);
			if (iMusicWaveNumber_ < 0 || GetFileAttributesA(sPath.c_str()) == INVALID_FILE_ATTRIBUTES)
			{
				if (!sPath.empty())
					DebugPrint("[WinningLiveScene] 曲を読めないので、曲なしで踊らせる: %s\n", sPath.c_str());
				iMusicWaveNumber_ = -1;
				bIsMusicLoaded_ = true;
				return;
			}

			/* wav は丸ごとメモリへ読むので重い。裏のスレッドで読む。*/
			const int iNumber = iMusicWaveNumber_;
			stMusicLoadThread_ = std::thread([this, sPath, iNumber]()
				{
					g_soundEngine->ResistWaveFileBank(iNumber, sPath.c_str());
					bIsMusicLoaded_ = true;
				});
		}


		void WinningLiveScene::UpdateLoading()
		{
			/* 踊り手の読み込みを進める。何人そろったかを出しておく(ASCII だけにする。フォントに無い文字は落ちる)。*/
			const bool bIsDancerLoading = stLineup_.UpdateLoading();
			wchar_t aText[64] = {};
			swprintf_s(aText, L"NOW LOADING  %d / %d", stLineup_.GetReadyCount(), stLineup_.GetDancerCount());
			stLoadingFont_.SetText(aText);
			SetCenterPosition(stLoadingFont_, fLoadingTopY_);

			/* 全員と曲がそろったら始める。*/
			if (bIsDancerLoading || !bIsMusicLoaded_)
				return;

			if (stMusicLoadThread_.joinable())
				stMusicLoadThread_.join();

			SetUpCamera();
			StartLive();
		}


		void WinningLiveScene::SetUpCamera()
		{
			/* カメラのモーションがあれば、最初の位置に置く(以降は UpdateLive が曲の時刻で動かす)。*/
			if (stCameraMotion_.IsValid())
			{
				g_camera3D->SetNear(fCameraNear_);
				g_camera3D->SetFar(fCameraFar_);
				stCameraMotion_.Apply(0.0f);
				return;
			}

			/* 全員が立つ範囲と、いちばん高い背丈。*/
			Vector3 vMin;
			Vector3 vMax;
			stLineup_.GetStageBounds(vMin, vMax);
			const float fHeight = vMax.y;
			const float fDepth = vMax.z - vMin.z;

			/*
			 * 横に全員が入る距離と、1人を映すときの距離の、遠いほうまで引く。
			 * 横の画角は縦の画角と画面の横縦比から求める。
			 */
			const float fViewAngle = Math::DegToRad(fViewAngleDegree_);
			const float fHalfViewAngleX = atanf(tanf(fViewAngle * 0.5f) * fScreenAspect_);
			const float fCenterX = (vMin.x + vMax.x) * 0.5f;
			const float fFitDistance = stLineup_.CalcFitDistance(fCenterX, fHeight * fSideMarginRate_, fHalfViewAngleX);
			const float fDistance = (std::max)(fHeight * fCameraBackRate_, fFitDistance);

			/* 列が深いほどカメラを持ち上げて見下ろし、後ろの人が前の人に隠れないようにする。*/
			const Vector3 vLookAt = { fCenterX, fHeight * fCameraLookRate_, vMin.z + fDepth * fLookDepthRate_ };
			const Vector3 vEyePosition = { fCenterX, fHeight * fCameraUpRate_ + fDepth * fLiftPerDepthRate_, vMin.z - fDistance };

			g_camera3D->SetTarget(vLookAt);
			g_camera3D->SetPosition(vEyePosition);
			g_camera3D->SetUp(Vector3::AxisY);
			g_camera3D->SetViewAngle(fViewAngle);
			g_camera3D->SetNear(fCameraNear_);
			g_camera3D->SetFar(fCameraFar_);
			g_camera3D->Update();
		}


		void WinningLiveScene::StartLive()
		{
			bIsLiveStarted_ = true;

			/* 照明を組む。踊り手は照明の色の光を受けるようにする。ライブの長さは曲か、いちばん長い踊り。*/
			const bool bHasMusic = iMusicWaveNumber_ >= 0 && g_soundEngine->GetWaveFileBank().FindWaveFile(iMusicWaveNumber_);
			fLiveEndSecond_ = stLineup_.GetEndSecond();
			Vector3 vMin;
			Vector3 vMax;
			stLineup_.GetStageBounds(vMin, vMax);
			stLineup_.SetSceneLighting(true, 1.0f);

			/* 曲があれば流す。登録に失敗していたら曲なしで進める(鳴らせない音源を作ると落ちる)。*/
			if (bHasMusic)
			{
				pMusic_ = NewGO<SoundSource>(0, "winningLiveMusic");
				pMusic_->Init(iMusicWaveNumber_);
				pMusic_->SetVolume(g_soundEngine->GetBgmVolume() * stStatus_.fMusicVolume_);
				pMusic_->Play(false);
				fPrevMusicSecond_ = 0.0f;
				stLightShow_.Begin(stLightStatus_, vMin, vMax, pMusic_->GetTotalTime());
				return;
			}

			/* 曲が無ければ時計で進め、いちばん遅く踊り終わったら終わる。*/
			stLightShow_.Begin(stLightStatus_, vMin, vMax, fLiveEndSecond_);
			stLiveClock_.Start();
		}


		bool WinningLiveScene::UpdateLive()
		{
			/* 曲があれば、曲の再生位置に合わせる(フレームの揺れや処理落ちでずれないように)。*/
			if (pMusic_ != nullptr)
			{
				/* 曲の終わり際に再生位置が一瞬0へ戻ることがあるので、大きく戻ったときは前の時刻のままにする。*/
				const float fPlaySecond = pMusic_->GetPlayTime();
				const bool bIsRewound = fPlaySecond + fMusicRewindSecond_ < fPrevMusicSecond_;
				if (pMusic_->IsPlaying() && !bIsRewound)
					fPrevMusicSecond_ = fPlaySecond;

				stLineup_.SyncTime(fPrevMusicSecond_ - stStatus_.fMusicOffset_);
				stCameraMotion_.Apply(fPrevMusicSecond_ - stStatus_.fMusicOffset_);
				UpdateLeadPositions();
				stLightShow_.Update(fPrevMusicSecond_, g_gameTime->GetFrameDeltaTime());
				return !pMusic_->IsPlaying();
			}

			/* 曲が無ければ、始めてからの実経過秒で合わせる。踊りが誰にも無ければ終わらない(Enter で抜ける)。*/
			stLiveClock_.Stop();
			const float fElapsed = static_cast<float>(stLiveClock_.GetElapsed());
			stLineup_.SyncTime(fElapsed);
			stCameraMotion_.Apply(fElapsed);
			UpdateLeadPositions();
			stLightShow_.Update(fElapsed, g_gameTime->GetFrameDeltaTime());
			return fLiveEndSecond_ > 0.0f && fElapsed >= fLiveEndSecond_;
		}


		void WinningLiveScene::UpdateLeadPositions()
		{
			/* フォロースポットで追うセンターの人の位置を、照明へ渡す。*/
			stLineup_.GetLeadPositions(stLightStatus_.iFollowSpotCount_, vecLeadPositions_);
			stLightShow_.SetLeadPositions(vecLeadPositions_);
		}
	}
}
