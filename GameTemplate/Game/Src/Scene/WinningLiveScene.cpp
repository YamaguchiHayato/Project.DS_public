#include "stdafx.h"
#include "WinningLiveScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/InputObserver.h"
#include "Src/System/AnyKeyInput.h"
#include "Src/Scene/Live/LiveTransition.h"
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
	const float fCameraFar_ = 4000.0f;			//! カメラの奥の面。ステージのモデル(街の背景など)を奥まで写せるよう遠くする。
	const float fDofMinStart_ = 8.0f;			//! 奥のぼけ: ピントからぼけ始めるまでの奥行きの最小(寄りでも、隣の人までぼけないように)。
	const float fDofMinFull_ = 30.0f;			//! 奥のぼけ: ぼけ始めてから最大になるまでの奥行きの最小。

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
	/*
	 * 見出し(WINNING LIVE)と操作ガイド(ENTER でタイトルへ)は、ライブの絵を邪魔しないよう最初は隠しておく。
	 * どれかキーを押したら出し、何も押さずに fOverlayShowSecond_ たったら薄れて消える。
	 */
	const float fOverlayShowSecond_ = 4.0f;	//! 押してから出しておく秒数。
	const float fOverlayFadeSecond_ = 0.4f;	//! 出る・消えるのにかける秒数。
	const Vector4 vFontShadowColor_ = { 0.0f, 0.0f, 0.0f, 1.0f };	//! 文字の影の色(濃さは文字に合わせる)。

	/* 終演と暗転。*/
	const float fEndingLiftRate_ = 0.6f;		//! 引いた先で、カメラをさらに持ち上げる高さ(背丈に対する倍率)。会場全体を見下ろす。
	const char* sFadeSpritePath_ = "Assets/sprite/white.dds";	//! 暗転の幕(白い画像に黒を掛けて使う)。
	const float fScreenWidth_ = 1920.0f;		//! 幕の幅(画面いっぱい)。
	const float fScreenHeight_ = 1080.0f;		//! 幕の高さ。

	/**
	 * @brief 0〜1 の割合を、ゆっくり始まりゆっくり終わる割合にする。
	 */
	float SmoothRate(float fRate)
	{
		const float f = (std::max)(0.0f, (std::min)(1.0f, fRate));
		return f * f * (3.0f - 2.0f * f);
	}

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

			/* 奥のぼけはライブだけのもの。ほかのシーンへ持ち越さない。*/
			g_renderingEngine->SetDepthOfField(false, 0.0f, 0.0f, 0.0f, 0.0f);

			/* 曲と歓声を止めて片付ける。*/
			if (pMusic_ != nullptr)
			{
				DeleteGO(pMusic_);
				pMusic_ = nullptr;
			}
			if (pCheer_ != nullptr)
			{
				DeleteGO(pCheer_);
				pCheer_ = nullptr;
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

			/* 暗転の幕。始めは透明。*/
			stFadeSprite_.Init(sFadeSpritePath_, fScreenWidth_, fScreenHeight_);
			stFadeSprite_.SetPosition(Vector3::Zero);
			stFadeSprite_.SetMulColor({ 0.0f, 0.0f, 0.0f, 0.0f });
			stFadeSprite_.Update();

			/* 設定を読み直し、踊り手と曲の読み込みを裏で始める。読み込みの間もフレームは止めない。*/
			stStatus_ = nsData::WinningLiveTable::Load();
			stLightStatus_ = nsData::LiveLightTable::Load(stStatus_.sSongFolder_);
			stLineup_.Begin(stStatus_);
			stStageModel_.Begin(stStatus_);
			stProps_.Begin(stStatus_);

			/* カメラのモーションは小さい(キーだけ)ので、ここで読み切る。*/
			if (!stStatus_.sCameraMotionPath_.empty())
			{
				const float fCameraFps = (stStatus_.fCameraMotionFps_ > 0.0f) ? stStatus_.fCameraMotionFps_ : stStatus_.fDefaultMotionFps_;
				stCameraMotion_.Load(stStatus_.sCameraMotionPath_, fCameraFps);
				for (const nsData::LiveCameraShift& stShift : stStatus_.vecCameraShifts_)
					stCameraMotion_.AddShift(stShift.fStartSecond_, stShift.fEndSecond_, stShift.afOffset_);
			}
			BeginLoadMusic();
			return true;
		}


		void WinningLiveScene::Update()
		{
			/*
			 * 読み込み → 踊る → 終演 → 暗転 → タイトル。
			 * 終演は、曲と全員の踊りが終わったら始める(踊りが曲より長ければ、最後の決めポーズまで踊りきってから)。
			 */
			const float fDeltaTime = g_gameTime->GetFrameDeltaTime();
			switch (enPhase_)
			{
			case EnPhase::Loading:
				UpdateLoading();
				break;
			case EnPhase::Live:
				if (UpdateLive())
					BeginEnding();
				break;
			case EnPhase::Ending:
				UpdateEnding(fDeltaTime);
				break;
			case EnPhase::FadeOut:
				UpdateFadeOut(fDeltaTime);
				break;
			case EnPhase::Leaving:
				break;
			}

			/* リザルトで押した Enter で即抜けしないよう、少しの間は受け付けない。読み込み中でも抜けられる。抜けるときも暗転を挟む。*/
			fInputGuardTimer_ += fDeltaTime;
			const bool bIsTransitioning = FindGO<LiveTransition>(LiveTransition::sObjectName_) != nullptr;
			const bool bIsInputReady = (fInputGuardTimer_ >= fInputGuardTime_) && !bIsTransitioning;

			/*
			 * Enter でタイトルへ抜けるのは、操作ガイドが出ているときだけ。
			 * 隠れている間に押したキー(Enter も)は、文字を出すだけにする(うっかり抜けないように)。
			 */
			const bool bIsOverlayShown = fOverlayShowTimer_ > 0.0f;
			const bool bIsSkip = bIsInputReady && bIsOverlayShown
				&& nsData::InputObserver::Get().IsTrigger(nsData::EnAction::Confirm);
			if (bIsSkip && enPhase_ != EnPhase::FadeOut && enPhase_ != EnPhase::Leaving)
				BeginFadeOut();

			const bool bIsAnyKeyPress = nsSystem::IsAnyKeyPress();
			const bool bIsAnyKeyTrigger = bIsInputReady && bIsAnyKeyPress && !bWasAnyKeyPress_;
			bWasAnyKeyPress_ = bIsAnyKeyPress;
			UpdateOverlay(bIsAnyKeyTrigger, fDeltaTime);
		}


		void WinningLiveScene::UpdateOverlay(bool bIsAnyKeyTrigger, float fDeltaTime)
		{
			/* 押したら出しておく時間を数え直す。押さなければ減っていき、0 になったら薄れて消える。*/
			if (bIsAnyKeyTrigger)
				fOverlayShowTimer_ = fOverlayShowSecond_;
			else
				fOverlayShowTimer_ = (std::max)(0.0f, fOverlayShowTimer_ - fDeltaTime);

			const float fTarget = (fOverlayShowTimer_ > 0.0f) ? 1.0f : 0.0f;
			const float fStep = (fOverlayFadeSecond_ > 0.0f) ? fDeltaTime / fOverlayFadeSecond_ : 1.0f;
			if (fOverlayAlpha_ < fTarget)
				fOverlayAlpha_ = (std::min)(fTarget, fOverlayAlpha_ + fStep);
			else
				fOverlayAlpha_ = (std::max)(fTarget, fOverlayAlpha_ - fStep);

			/* 文字と影の濃さを合わせる(影だけ残って黒い文字が見えないように)。*/
			Vector4 vTitleColor = vTitleColor_;
			vTitleColor.w *= fOverlayAlpha_;
			stTitleFont_.SetColor(vTitleColor);
			Vector4 vGuideColor = vGuideColor_;
			vGuideColor.w *= fOverlayAlpha_;
			stGuideFont_.SetColor(vGuideColor);
			Vector4 vShadowColor = vFontShadowColor_;
			vShadowColor.w *= fOverlayAlpha_;
			stTitleFont_.SetShadowParam(true, 0.0f, vShadowColor);
			stGuideFont_.SetShadowParam(true, 0.0f, vShadowColor);
		}


		void WinningLiveScene::Render(RenderContext& rc)
		{
			/*
			 * 踊り手は描画エンジンの専用パスが描く。ここでは文字と暗転の幕を描く。
			 * 見出しと操作ガイドは、出ているときだけ描く(最初は隠してある)。
			 * ライブ中の幕(幕開け)は文字の下に敷き、真っ黒な間に押しても文字が見えるようにする。
			 * 抜けるときの暗転は文字ごと暗くするので、文字の上に重ねる。
			 */
			if (enPhase_ == EnPhase::Loading)
				stLoadingFont_.Draw(rc);
			const bool bIsCurtainUnderText = enPhase_ == EnPhase::Live;
			if (bIsCurtainUnderText && fFadeAlpha_ > 0.0f)
				stFadeSprite_.Draw(rc);
			if (fOverlayAlpha_ > 0.0f)
			{
				stTitleFont_.Draw(rc);
				stGuideFont_.Draw(rc);
			}
			if (!bIsCurtainUnderText && fFadeAlpha_ > 0.0f)
				stFadeSprite_.Draw(rc);
		}


		void WinningLiveScene::BeginLoadMusic()
		{
			/*
			 * 曲と歓声の波形の番号を決める。読めないものは -1 にして、無しで進める(曲が無ければ踊りだけ、歓声が無ければ音なしで終演)。
			 * 番号は、ファイルがあるときだけ割り当てる(無いファイルに番号を使わない)。
			 */
			const auto FindWaveNumber = [](const std::string& sPath, const char* pWhat) -> int
				{
					if (sPath.empty())
						return -1;

					const int iNumber = (GetFileAttributesA(sPath.c_str()) == INVALID_FILE_ATTRIBUTES) ? -1 : FindMusicWaveNumber(sPath);
					if (iNumber < 0)
						DebugPrint("[WinningLiveScene] %sを読めないので、無しで進める: %s\n", pWhat, sPath.c_str());
					return iNumber;
				};
			const std::string sMusicPath = stStatus_.sMusicPath_;
			const std::string sCheerPath = stStatus_.sCheerPath_;
			iMusicWaveNumber_ = FindWaveNumber(sMusicPath, "曲");
			iCheerWaveNumber_ = FindWaveNumber(sCheerPath, "歓声");
			if (iMusicWaveNumber_ < 0 && iCheerWaveNumber_ < 0)
			{
				bIsMusicLoaded_ = true;
				return;
			}

			/* wav は丸ごとメモリへ読むので重い。裏のスレッドで読む。*/
			const int iMusicNumber = iMusicWaveNumber_;
			const int iCheerNumber = iCheerWaveNumber_;
			stMusicLoadThread_ = std::thread([this, sMusicPath, iMusicNumber, sCheerPath, iCheerNumber]()
				{
					if (iMusicNumber >= 0)
						g_soundEngine->ResistWaveFileBank(iMusicNumber, sMusicPath.c_str());
					if (iCheerNumber >= 0)
						g_soundEngine->ResistWaveFileBank(iCheerNumber, sCheerPath.c_str());
					bIsMusicLoaded_ = true;
				});
		}


		void WinningLiveScene::UpdateLoading()
		{
			/* 踊り手の読み込みを進める。何人そろったかを出しておく(ASCII だけにする。フォントに無い文字は落ちる)。*/
			const bool bIsDancerLoading = stLineup_.UpdateLoading();
			const bool bIsStageLoading = stStageModel_.UpdateLoading();
			const bool bIsPropLoading = stProps_.UpdateLoading();
			wchar_t aText[64] = {};
			swprintf_s(aText, L"NOW LOADING  %d / %d", stLineup_.GetReadyCount(), stLineup_.GetDancerCount());
			stLoadingFont_.SetText(aText);
			SetCenterPosition(stLoadingFont_, fLoadingTopY_);

			/* 全員とステージと曲がそろったら始める。*/
			if (bIsDancerLoading || bIsStageLoading || bIsPropLoading || !bIsMusicLoaded_)
				return;

			if (stMusicLoadThread_.joinable())
				stMusicLoadThread_.join();
			bIsLoadFinished_ = true;

			/* リザルトからワイプで入ってきたときは、幕が開き始めるまで待つ(幕の裏で曲が始まらないように)。*/
			const LiveTransition* pTransition = FindGO<LiveTransition>(LiveTransition::sObjectName_);
			if (pTransition != nullptr && pTransition->IsCovering())
				return;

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

			Vector3 vEyePosition;
			Vector3 vLookAt;
			CalcFrontShot(1.0f, vEyePosition, vLookAt);
			g_camera3D->SetTarget(vLookAt);
			g_camera3D->SetPosition(vEyePosition);
			g_camera3D->SetUp(Vector3::AxisY);
			g_camera3D->SetViewAngle(Math::DegToRad(fViewAngleDegree_));
			g_camera3D->SetNear(fCameraNear_);
			g_camera3D->SetFar(fCameraFar_);
			g_camera3D->Update();
		}


		void WinningLiveScene::CalcFrontShot(float fBackRate, Vector3& vOutEye, Vector3& vOutTarget) const
		{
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
			const float fDistance = (std::max)(fHeight * fCameraBackRate_, fFitDistance) * fBackRate;

			/* 列が深いほどカメラを持ち上げて見下ろし、後ろの人が前の人に隠れないようにする。*/
			vOutTarget = { fCenterX, fHeight * fCameraLookRate_, vMin.z + fDepth * fLookDepthRate_ };
			vOutEye = { fCenterX, fHeight * fCameraUpRate_ + fDepth * fLiftPerDepthRate_, vMin.z - fDistance };
		}


		void WinningLiveScene::StartLive()
		{
			enPhase_ = EnPhase::Live;
			fLiveSecond_ = stStatus_.fStartSecond_;	/* 曲の頭を飛ばす曲は、その時刻から始める。*/
			UpdateOpening();	/* 幕開けの幕を使う曲は、最初のフレームから隠しておく。*/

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
				SetSoundRate(1.0f, 1.0f);
				pMusic_->Play(false, stStatus_.fStartSecond_);
				stLightShow_.Begin(stLightStatus_, vMin, vMax, pMusic_->GetTotalTime());
				return;
			}

			/* 曲が無ければ時計で進め、いちばん遅く踊り終わったら終わる。*/
			stLightShow_.Begin(stLightStatus_, vMin, vMax, fLiveEndSecond_);
			stLiveClock_.Start();
		}


		void WinningLiveScene::UpdateOpening()
		{
			/* 幕開けの黒い幕。決めた時刻までは真っ黒、そこから fadeSecond で溶かす。幕を使わない曲では何もしない。*/
			const float fBlack = stStatus_.fOpeningBlackSecond_;
			if (fBlack <= 0.0f)
				return;
			const float fFade = stStatus_.fOpeningFadeSecond_;
			const float fRate = (fLiveSecond_ < fBlack) ? 1.0f
				: ((fFade > 0.0f) ? (std::max)(0.0f, 1.0f - (fLiveSecond_ - fBlack) / fFade) : 0.0f);
			if (fRate == fFadeAlpha_)
				return;
			fFadeAlpha_ = fRate;
			stFadeSprite_.SetMulColor({ 0.0f, 0.0f, 0.0f, fFadeAlpha_ });
			stFadeSprite_.Update();
		}


		bool WinningLiveScene::UpdateLive()
		{
			/*
			 * 曲があれば、曲の再生位置に合わせる(フレームの揺れや処理落ちでずれないように)。
			 * 曲が終わったあとは、踊りが曲より長ければ踊りきるまで、フレームの時間で進める。
			 */
			bool bIsMusicPlaying = false;
			if (pMusic_ != nullptr)
			{
				/* 曲の終わり際に再生位置が一瞬0へ戻ることがあるので、大きく戻ったときは前の時刻のままにする。*/
				const float fPlaySecond = pMusic_->GetPlayTime();
				const bool bIsRewound = fPlaySecond + fMusicRewindSecond_ < fLiveSecond_;
				bIsMusicPlaying = pMusic_->IsPlaying();
				if (bIsMusicPlaying && !bIsRewound)
					fLiveSecond_ = fPlaySecond;
				else if (!bIsMusicPlaying)
					fLiveSecond_ += g_gameTime->GetFrameDeltaTime();
			}
			else
			{
				stLiveClock_.Stop();
				fLiveSecond_ = stStatus_.fStartSecond_ + static_cast<float>(stLiveClock_.GetElapsed());
			}
			ApplyLiveTime(fLiveSecond_, true);
			UpdateOpening();

			/* 終演を始める時刻が決めてあれば、そこで締める(MV のように曲の途中で終わる版)。*/
			if (stStatus_.fEndingStartSecond_ > 0.0f && fLiveSecond_ >= stStatus_.fEndingStartSecond_)
				return true;

			/* 曲と全員の踊りが終わったら終わり。曲も踊りも無ければ終わらない(Enter で抜ける)。*/
			if (pMusic_ == nullptr && fLiveEndSecond_ <= 0.0f)
				return false;

			const float fDanceSecond = fLiveSecond_ - ((pMusic_ != nullptr) ? stStatus_.fMusicOffset_ : 0.0f);
			return !bIsMusicPlaying && fDanceSecond >= fLiveEndSecond_;
		}


		void WinningLiveScene::ApplyLiveTime(float fSecond, bool bUseCameraMotion)
		{
			/* 踊りとカメラは、曲の頭の無音ぶん(offset)を引いた時刻で合わせる。照明は曲の時刻のまま。*/
			const float fDanceSecond = fSecond - ((pMusic_ != nullptr) ? stStatus_.fMusicOffset_ : 0.0f);
			stLineup_.SyncTime(fDanceSecond);
			if (bUseCameraMotion)
				stCameraMotion_.Apply(fDanceSecond);
			UpdateLeadPositions();
			stLightShow_.Update(fSecond, g_gameTime->GetFrameDeltaTime());
			stStageModel_.ApplyTints(stLightStatus_.vecStageTints_, fSecond);
			stStageModel_.ApplyScreens(stLightStatus_.vecStageScreens_, fSecond);
			stProps_.Update(fSecond);
			stProps_.ApplyScreens(stLightStatus_.vecStageScreens_, fSecond);

			/* 照明のきっかけで決まる、踊り手の縁の光とステージのもや(逆光のシルエットや、光が空気に回った感じ)。*/
			const LiveLightShow::AirLook& stAir = stLightShow_.GetAirLook();
			stLineup_.SetRimLook(stAir.fRim_, stAir.vRimColor_, stAir.fRimPower_);
			stStageModel_.ApplyHaze(stAir.vHazeColor_, stAir.fHaze_, stLightStatus_);
		}


		void WinningLiveScene::UpdateLeadPositions()
		{
			/* フォロースポットで追うセンターの人の位置を、照明へ渡す。*/
			stLineup_.GetLeadPositions(stLightStatus_.iFollowSpotCount_, vecLeadPositions_);
			stLightShow_.SetLeadPositions(vecLeadPositions_);
			UpdateDepthOfField();
		}


		void WinningLiveScene::UpdateDepthOfField()
		{
			if (!stLightStatus_.bIsDofEnabled_)
			{
				g_renderingEngine->SetDepthOfField(false, 0.0f, 0.0f, 0.0f, 0.0f);
				return;
			}

			/*
			 * ピントは、カメラに映っている踊り手のうち、いちばん手前の人(胸の高さ)に合わせる。
			 * 寄りのカットではその人がくっきり、引きのカットでは前の列から少し奥までがくっきり残る。
			 */
			stLineup_.GetLeadPositions(stLineup_.GetDancerCount(), vecFocusPositions_);
			const Vector3 vEye = g_camera3D->GetPosition();
			Vector3 vForward = g_camera3D->GetTarget() - vEye;
			vForward.Normalize();
			const float fCone = cosf(g_camera3D->GetViewAngle() * 0.6f);
			float fFocus = -1.0f;
			for (const Vector3& vPosition : vecFocusPositions_)
			{
				Vector3 vTo = vPosition - vEye;
				const float fDistance = vTo.Length();
				if (fDistance <= 0.01f)
					continue;
				vTo /= fDistance;
				if (vTo.Dot(vForward) < fCone)
					continue;
				if (fFocus < 0.0f || fDistance < fFocus)
					fFocus = fDistance;
			}

			/* 映っている人がいなければ、ぼかさない(背景だけのカットをぼかしきらない)。*/
			if (fFocus < 0.0f)
			{
				g_renderingEngine->SetDepthOfField(false, 0.0f, 0.0f, 0.0f, 0.0f);
				return;
			}
			const float fStart = (std::max)(fDofMinStart_, fFocus * stLightStatus_.fDofStartRate_);
			const float fFull = (std::max)(fDofMinFull_, fFocus * stLightStatus_.fDofFullRate_);
			g_renderingEngine->SetDepthOfField(true, fFocus, fStart, fFull, stLightStatus_.fDofStrength_);
		}


		void WinningLiveScene::BeginEnding()
		{
			enPhase_ = EnPhase::Ending;
			fEndingTimer_ = 0.0f;
			if (!stStatus_.bIsEndingEnabled_)
			{
				BeginFadeOut();
				return;
			}

			/* 白い全灯と締めの特効。finale を切った曲は、照明はそれまでのきっかけのまま締める。*/
			if (stStatus_.bIsEndingFinaleEnabled_)
				stLightShow_.BeginFinale(fLiveSecond_, stStatus_.bIsEndingEffectEnabled_);

			/* 今のカメラから、会場全体を見下ろす所まで引く。*/
			vEndingFromEye_ = g_camera3D->GetPosition();
			vEndingFromTarget_ = g_camera3D->GetTarget();
			vEndingFromUp_ = g_camera3D->GetUp();
			fEndingFromViewAngle_ = g_camera3D->GetViewAngle();
			CalcFrontShot(stStatus_.fEndingCameraBackRate_, vEndingToEye_, vEndingToTarget_);
			Vector3 vMin;
			Vector3 vMax;
			stLineup_.GetStageBounds(vMin, vMax);
			vEndingToEye_.y += vMax.y * fEndingLiftRate_;

			/* 歓声。登録に失敗していたら鳴らさない(鳴らせない音源を作ると落ちる)。*/
			fCheerRate_ = 1.0f;
			if (iCheerWaveNumber_ >= 0 && g_soundEngine->GetWaveFileBank().FindWaveFile(iCheerWaveNumber_))
			{
				pCheer_ = NewGO<SoundSource>(0, "winningLiveCheer");
				pCheer_->Init(iCheerWaveNumber_);
				SetSoundRate(1.0f, fCheerRate_);
				pCheer_->Play(false);
			}
		}


		void WinningLiveScene::UpdateEnding(float fDeltaTime)
		{
			/* 踊りは時刻を進めて続ける(踊りの終わりまで来ていれば最後の姿勢で止まる)。照明と特効も動かし続ける。*/
			fEndingTimer_ += fDeltaTime;
			fLiveSecond_ += fDeltaTime;
			const bool bIsCameraPull = stStatus_.bIsEndingCameraPullEnabled_;
			ApplyLiveTime(fLiveSecond_, !bIsCameraPull);

			/* カメラを引く。ゆっくり動き出して、ゆっくり止まる。引かない曲は、カメラのモーションのまま。*/
			const float fWhite = stStatus_.fEndingWhiteSecond_;
			if (bIsCameraPull)
			{
				const float fPull = SmoothRate((fWhite > 0.0f) ? fEndingTimer_ / fWhite : 1.0f);
				Vector3 vEye;
				Vector3 vTarget;
				Vector3 vUp;
				vEye.Lerp(fPull, vEndingFromEye_, vEndingToEye_);
				vTarget.Lerp(fPull, vEndingFromTarget_, vEndingToTarget_);
				vUp.Lerp(fPull, vEndingFromUp_, Vector3::AxisY);
				vUp.Normalize();
				const float fViewAngle = fEndingFromViewAngle_ + (Math::DegToRad(fViewAngleDegree_) - fEndingFromViewAngle_) * fPull;
				g_camera3D->SetPosition(vEye);
				g_camera3D->SetTarget(vTarget);
				g_camera3D->SetUp(vUp);
				g_camera3D->SetViewAngle(fViewAngle);
				g_camera3D->Update();
			}

			/* 全灯のあと、照明と歓声を一緒に落とす。センターのフォロースポットは残る。*/
			const float fDim = stStatus_.fEndingDimSecond_;
			const float fDimRate = (fDim > 0.0f) ? (std::min)(1.0f, (std::max)(0.0f, fEndingTimer_ - fWhite) / fDim) : (fEndingTimer_ >= fWhite ? 1.0f : 0.0f);
			fCheerRate_ = 1.0f - SmoothRate(fDimRate);
			stLightShow_.SetDim(fCheerRate_);
			SetSoundRate(1.0f, fCheerRate_);

			if (fEndingTimer_ >= fWhite + fDim)
				BeginFadeOut();
		}


		void WinningLiveScene::BeginFadeOut()
		{
			/* ライブの途中なら、カメラのモーションはそのまま動かし続ける(暗転の間も絵を止めない)。*/
			bIsFadeWithCameraMotion_ = enPhase_ == EnPhase::Live;
			enPhase_ = EnPhase::FadeOut;
			fFadeTimer_ = 0.0f;
			fFadeFromMusicRate_ = 1.0f;
			fFadeFromCheerRate_ = fCheerRate_;
			fFadeFromAlpha_ = fFadeAlpha_;
			UpdateFadeOut(0.0f);
		}


		void WinningLiveScene::UpdateFadeOut(float fDeltaTime)
		{
			/* ライブが始まっていれば、暗転の間も踊りと照明を進める。*/
			fFadeTimer_ += fDeltaTime;
			if (stLightShow_.IsBegun())
			{
				fLiveSecond_ += fDeltaTime;
				ApplyLiveTime(fLiveSecond_, bIsFadeWithCameraMotion_);
			}

			/* 幕を濃くし、曲と歓声を小さくする。*/
			const float fFade = stStatus_.fEndingFadeSecond_;
			const float fRate = (fFade > 0.0f) ? (std::min)(1.0f, fFadeTimer_ / fFade) : 1.0f;
			fFadeAlpha_ = fFadeFromAlpha_ + (1.0f - fFadeFromAlpha_) * fRate;	/* 幕開けの途中なら、今の濃さから濃くする。*/
			stFadeSprite_.SetMulColor({ 0.0f, 0.0f, 0.0f, fFadeAlpha_ });
			stFadeSprite_.Update();
			SetSoundRate(fFadeFromMusicRate_ * (1.0f - fRate), fFadeFromCheerRate_ * (1.0f - fRate));

			/* 真っ暗になったら、ローディング画面を挟んでタイトルへ(幕で覆った状態から始め、タイトルが出たらワイプで開く)。*/
			if (fRate >= 1.0f)
			{
				enPhase_ = EnPhase::Leaving;
				if (pGameFlow_ != nullptr)
				{
					LiveTransition* pTransition = NewGO<LiveTransition>(LiveTransition::iPriority_, LiveTransition::sObjectName_);
					pTransition->Begin(pGameFlow_, EnSceneID::Title, true);
				}
			}
		}


		void WinningLiveScene::SetSoundRate(float fMusicRate, float fCheerRate)
		{
			if (pMusic_ != nullptr)
				pMusic_->SetVolume(g_soundEngine->GetBgmVolume() * stStatus_.fMusicVolume_ * fMusicRate);
			if (pCheer_ != nullptr)
				pCheer_->SetVolume(g_soundEngine->GetSeVolume() * stStatus_.fCheerVolume_ * fCheerRate);
		}
	}
}
