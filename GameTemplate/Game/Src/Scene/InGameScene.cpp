#include "stdafx.h"
#include "InGameScene.h"
#include "Src/Actor/Character/Player/Player.h"
#include "Tracer.h"
#include "WeaponInventory.h"
#include "Src/Actor/Character/Enemy/CommonEnemy.h"
#include "Src/Actor/Stage/Stage.h"
#include "Src/Scene/GameFlow.h"
#include "Src/Event/EventBus.h"
#include "Src/Rule/ResolveGameWinner.h"
#include "Src/UI/InGameHud.h"
#include "Src/UI/InGame/InGameUIManager.h"
#include "Src/Director/EnemyDirector.h"
#include "Src/System/GamePause.h"
#include "Src/Item/PipeBomb.h"
#include "Src/Item/Pickup.h"
#include "Src/InputObserver.h"
#include "Src/UI/Pause/PauseUI.h"
#include "Src/UI/Title/TitleShared.h"
#include "Src/Sound/Types.h"
#include "Src/Build/InGameLoader.h"
#include "Src/Debug/MenuSmokeTest.h"
#include "system/system.h"
#include "GraphicsSetting.h" //! 別ソリューション。
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace
{
	const float fDefaultViewAngle_ = 0.0f;	//! 通常時の画角(0のときは起動時の値を使う)。
	const Vector3 vPlayerStartPos_ = Vector3::Zero;			//! プレイヤーの開始位置。
	const int iViewModeKey_ = 'T';				//! 一人称/三人称を切り替えるキー(デバッグ用)。

	/*
	 * 三人称カメラの寄り引きは、モデルの実際の表示サイズに対する倍率で決める。
	 * 固定の距離にすると、モデルを差し替えて大きさが変わったとき画面から外れてしまうため。
	 */
	const float fThirdPersonBackRate_ = 2.2f;		//! カメラを後ろへ引く距離(モデルの大きさに対する倍率)。
	const float fThirdPersonUpRate_ = 0.5f;			//! カメラを持ち上げる高さ(同上)。
	const float fThirdPersonLookRate_ = 0.55f;		//! 注視点の高さ(同上。胸のあたり)。
	const float fThirdPersonMinSize_ = 50.0f;		//! モデルを測れなかったときに使う大きさ。

	/**
	 * @brief 視線を軸にして「上」を回し、傾けたカメラの上方向を作る。
	 * @param vLook 視線方向(正規化済み)。
	 * @param fRoll 傾ける角度(ラジアン)。
	 * @return 傾けた上方向。
	 */
	Vector3 MakeCameraUp(const Vector3& vLook, float fRoll)
	{
		Vector3 vUp = Vector3::AxisY;

		/* 傾きが無ければ真上のまま返す。*/
		if (fRoll == 0.0f)
			return vUp;

		Quaternion qRoll;
		qRoll.SetRotation(vLook, fRoll);
		qRoll.Apply(vUp);

		return vUp;
	}
	const char* sGroundModelPath_ = "Assets/modelData/ground.tkm";	//! 地面モデル。
	const float fGroundScale_ = 200.0f;								//! 地面の拡大率。
	/* VolumePointLight を大きくすると黒画面／固まりになる。通常球＋リムで目印にする。*/
	const char* sGoalBeaconModelPath_ = "Assets/modelData/zombie/Bite/vomit_sphere.tkm";
	const float fSafeRoomMarkerScale_ = 1.2f;						//! ゴール目印の拡大率（vomit_sphere 用）。
	const float fSafeRoomMarkerHeight_ = 120.0f;					//! ゴール目印を目線あたりに浮かせる高さ。
	const float fSafeRoomHeightTolerance_ = 200.0f;			//! 床と同じ階でのみクリアとする。
	const char* sPickupSpawnFilePath_ = "Assets/data/pickupSpawn_stage1.tsv";	//! 銃と物資の配置表(射撃場と同じステージなので同じ表を使う)。
	const float fIntroFlyoverTime_ = 2.6f;
	const float fIntroTravelTime_ = 3.75f;
	const float fIntroFadeOutStart_ = fIntroTravelTime_ + 0.75f;
	const float fIntroReturnTime_ = fIntroFadeOutStart_ + 0.25f;
	const float fIntroEndTime_ = fIntroReturnTime_ + 0.45f;
	const float fEndingTime_ = 1.8f;
	const float fStartCaptionY_ = -315.0f;
	const float fEndingCaptionY_ = -35.0f;
	const Vector3 vBeaconLightColor_ = { 1.0f, 0.76f, 0.34f };

	float SmoothStep(float fRate)
	{
		fRate = std::clamp(fRate, 0.0f, 1.0f);
		return fRate * fRate * (3.0f - 2.0f * fRate);
	}

	void SetCenteredCaption(FontRender& stFont, const wchar_t* pText, float fScale, float fY)
	{
		stFont.SetText(pText);
		stFont.SetScale(fScale);
		stFont.SetisDrawShadow(true);
		stFont.SetPosition(-stFont.MeasureText().x * 0.5f, fY, 0.0f);
	}

	/**
	 * @struct InGameSmokeState
	 * @brief  本編スモークテストの進行状態を保持する。
	 */
	struct InGameSmokeState
	{
		bool bLoggedIntroStart_ = false;						//! Intro 開始ログを出力済みか。
		bool bLoggedIntroReturn_ = false;						//! Intro 戻り演出ログを出力済みか。
		bool bLoggedDirector_ = false;							//! EnemyDirector 生成ログを出力済みか。
		int iPlayingFrames_ = 0;								//! Playing 開始からの経過フレーム数。
		int iFireFrames_ = 0;									//! 連射検証中の経過フレーム数。
		int iFireStartAmmo_ = -1;								//! 連射検証開始時の残弾数。
		double dFireTotalMs_ = 0.0;								//! 連射検証中の合計フレーム時間(ms)。
		double dFireMaxMs_ = 0.0;								//! 連射検証中の最大フレーム時間(ms)。
		int iPauseStage_ = 0;									//! ポーズ開閉検証の段階。
		int iPauseFrames_ = 0;									//! ポーズ検証中の待機フレーム数。
		std::chrono::steady_clock::time_point stLastTick_{};	//! 前フレームの計測時刻。
		bool bHasLastTick_ = false;								//! 前フレーム時刻を記録済みか。

		/**
		 * @brief 検証状態を初期値へ戻す。
		 */
		void Reset()
		{
			/* スモークテストの計測値と進行フラグを初期状態へ戻す。*/
			*this = InGameSmokeState{};

			/* 自動射撃の押しっぱなし状態も解除する。*/
			nsApp::nsDebug::IsInGameSmokeFireHeld() = false;
		}
	};
	InGameSmokeState stInGameSmoke_; //! 本編スモークテストの進行状態。
}


namespace nsApp
{
	namespace nsScene
	{
		InGameScene::~InGameScene()
		{
			/* BeginReturnToTitle 済みなら中は空振りする。*/
			TearDownWorld();
		}


		bool InGameScene::Start()
		{
			/* シーン開始時はポーズを解除しておく(前回のポーズが残らないように)。*/
			nsSystem::SetGamePaused(false);
			nsSystem::SetCinematicActive(true);

			/* エフェクト素材を登録し、このシーンのリストを有効にする(未配置の素材は無視される)。*/
			stEffectList_.Init();
			nsEffect::EffectList::SetActiveList(&stEffectList_);

			/* カメラを初期化する。*/
			InitCamera();

			/* イベントバスと勝敗管理を先に生成する(他GOが購読/発行できるように)。*/
			pEventBus_ = NewGO<nsEvent::EventBus>(0, "eventBus");
			pGameRule_ = NewGO<nsRule::ResolveGameWinner>(0, "gameRule");

			/* エフェクト再生係に通知を購読させる(発行元は演出を知らなくてよい)。*/
			stEffectListener_.Initialize(&stEffectList_);
			pEventBus_->Subscribe(&stEffectListener_);

			/* 戦績を数えるため、シーン自身も通知を購読する。*/
			pEventBus_->Subscribe(this);

			/* HP/武器 UI はカメラ演出が終わるまで作らない（Intro 前に出ないようにする）。*/

			/** ステージ生成 */
			pStage_ = FindGO<nsActor::Stage>("stage");
			if (pStage_ == nullptr)
			{
				pStage_ = NewGO<nsActor::Stage>(0, "stage");
				pStage_->Bind();
			}

			/* ステージのコライダを物理ワールドに登録する。*/
			else if (!pStage_->IsBinded())
				pStage_->Bind();


			/*
			 * 地面の当たり判定は、床のあるステージが入ってから用意する。
			 * 重力を使わない今は接地させる必要がなく、地面モデルから作った当たり判定が
			 * キャラクターと重なって見えない壁になってしまうため、ここでは作らない。
			 */

			/* ゴール(セーフルーム)の目印を置く。ここへ到達で勝利。*/
			stSafeRoomModel_.Init(sGoalBeaconModelPath_, nullptr, 0, enModelUpAxisY);
			stSafeRoomModel_.SetScale(Vector3(fSafeRoomMarkerScale_, fSafeRoomMarkerScale_, fSafeRoomMarkerScale_));
			stSafeRoomModel_.SetRimLight(1.6f, 2.0f, vBeaconLightColor_);
			{
				Vector3 vMarkerPos = vSafeRoomPos_;
				vMarkerPos.y += fSafeRoomMarkerHeight_;
				stSafeRoomModel_.SetPosition(vMarkerPos);
			}
			stSafeRoomModel_.Update();


			/* ステージ全体へ銃と物資を撒く。床に合わせるレイを使うので、ステージの当たり判定を登録した後に呼ぶ。*/
			if (!nsSystem::nsLoading::InGameLoader::GetAsset().IsPickupsSpawned())
				SpawnPickups();

			const auto& settings = nsData::GraphicsSetting::Get(); // レリックの配置と装備に使う難易度・解禁状態。
			if (settings.IsValpurgisAllowed() && !settings.IsValpurgisUnlocked())
				stPickupSpawner_.SpawnValpurgisRelic(nsActor::Valpurgis::GetRelicPosition());

			/* プレイヤーを生成する。*/
			CreatePlayer();

			/*
			 * タイトル立ち絵は隠して更新を止める（破棄はしない。join で固まるため）。
			 * 放置すると Intro カメラを上書きし、手が画面に残って固まったように見える。
			 */
			if (nsUI::TitleStage* pTitleStage = FindGO<nsUI::TitleStage>(nsUI::nsTitleShared::GO_NAME_TITLE_STAGE))
			{
				pTitleStage->SetVisible(false);
				pTitleStage->Deactivate();
			}

			/*
			 * 敵ディレクターは Intro 中に作らない。
			 * プール NewGO＋スポナー一式が演出と重なると黒画面で固まる。
			 */

			stCinematicOverlay_.Init("Assets/sprite/white.dds", FRAME_BUFFER_W, FRAME_BUFFER_H);
			SetCenteredCaption(stCinematicCaption_, L"ステージ最奥のセーフルームへ向かえ", 1.05f, fStartCaptionY_);
			SetCenteredCaption(stSkipHint_, L"ENTER  スキップ", 0.65f, fStartCaptionY_ - 56.0f);

			/* 開始直後は黒幕。Start のヒッチを黒で隠し、最初の Update でカメラ演出へ入る。*/
			stCinematicOverlay_.SetMulColor({ 0.0f, 0.0f, 0.0f, 1.0f });
			stCinematicOverlay_.Update();
			bDrawIntroText_ = false;
			fPhaseTime_ = 0.0f;
			enPhase_ = EnPhase::Intro;
			if (nsDebug::IsInGameSmokeTest())
			{
				stInGameSmoke_.Reset();
				nsDebug::AppendInGameSmokeLog("ingame_start_ok");
			}
			return true;
		}


		void InGameScene::Update()
		{
			/* フレーム時間を取得する。*/
			const float fDeltaTime = g_gameTime->GetFrameDeltaTime();

			if (enPhase_ == EnPhase::Intro)
			{
				UpdateIntro(fDeltaTime);
				return;
			}
			if (enPhase_ != EnPhase::Playing)
			{
				UpdateEnding(fDeltaTime);
				return;
			}

			/* Intro 明けに敵湧きを後付け（プール Init を演出と重ねない）。*/
			if (pEnemyDirector_ == nullptr && fPlayTime_ >= 0.8f)
				EnsureEnemyDirector();

			/* 前フレームの移動・ダメージで決着していれば、戦績を確定する。*/
			UpdateResultJudge();
			if (enPhase_ != EnPhase::Playing)
				return;

			/* ポーズ中はゲームを止める。*/
			if (nsSystem::IsGamePaused())
			{
				/* ポーズ中はポーズメニューを更新する。*/
				if (pPauseUI_ != nullptr)
				{
					/* ポーズメニューのコマンドを取得する。*/
					const nsUI::EnPauseCommand command = pPauseUI_->PopCommand();
					if (command == nsUI::EnPauseCommand::Title)
						BeginReturnToTitle();
				}
				if (nsDebug::IsInGameSmokeTest() && stInGameSmoke_.iPauseStage_ == 1)
				{
					stInGameSmoke_.iPauseFrames_++;
					if (stInGameSmoke_.iPauseFrames_ >= 5)
					{
						nsDebug::AppendInGameSmokeLog("pause_open_ok");
						nsSystem::SetGamePaused(false);
						stInGameSmoke_.iPauseStage_ = 2;
						stInGameSmoke_.iPauseFrames_ = 0;
					}
				}
				return;
			}

			/* 遊んでいる時間を数える(戦績に使う)。*/
			fPlayTime_ += fDeltaTime;

			/* 再生中エフェクトの寿命を進める。*/
			stEffectList_.Update(fDeltaTime);

			/* 各UIに情報を引き渡す。*/
			PushGameplayUiNotify();

			/* 一人称と三人称を切り替える(デバッグ用)。*/
			UpdateViewModeSwitch();

			/* カメラをプレイヤーへ追従させる。*/
			UpdateCamera();

			/* 本編自動動作チェック（-inGameSmokeTest）。*/
			if (nsDebug::IsInGameSmokeTest())
			{
				const auto now = std::chrono::steady_clock::now();
				double frameMs = 0.0;
				if (stInGameSmoke_.bHasLastTick_)
					frameMs = std::chrono::duration<double, std::milli>(now - stInGameSmoke_.stLastTick_).count();
				stInGameSmoke_.stLastTick_ = now;
				stInGameSmoke_.bHasLastTick_ = true;

				stInGameSmoke_.iPlayingFrames_++;
				if (stInGameSmoke_.iPlayingFrames_ == 1)
					nsDebug::AppendInGameSmokeLog("playing_frame_1");
				else if (stInGameSmoke_.iPlayingFrames_ == 5)
					nsDebug::AppendInGameSmokeLog("playing_frame_5");

				if (pEnemyDirector_ != nullptr && !stInGameSmoke_.bLoggedDirector_)
				{
					stInGameSmoke_.bLoggedDirector_ = true;
					nsDebug::AppendInGameSmokeLog("director_created");
				}

				/* 1) Playing開始後、フルオート射撃を90フレーム計測（連射の重さ検証）。*/
				if (stInGameSmoke_.iPlayingFrames_ >= 10 && stInGameSmoke_.iFireFrames_ < 90 && pPlayer_ != nullptr)
				{
					if (stInGameSmoke_.iFireFrames_ == 0)
					{
						pPlayer_->GetWeaponInventory().SwitchToSlot(nsWeapon::EnWeaponSlot::Main);
						if (auto* pWep = pPlayer_->GetWeaponInventory().GetCurrentWeapon())
							stInGameSmoke_.iFireStartAmmo_ = static_cast<int>(pWep->GetCurrentAmmo());
						nsDebug::IsInGameSmokeFireHeld() = true;
						nsDebug::AppendInGameSmokeLog("fire_burst_start");
					}
					else
					{
						stInGameSmoke_.dFireTotalMs_ += frameMs;
						if (frameMs > stInGameSmoke_.dFireMaxMs_)
							stInGameSmoke_.dFireMaxMs_ = frameMs;
					}
					stInGameSmoke_.iFireFrames_++;
					if (stInGameSmoke_.iFireFrames_ == 90)
					{
						nsDebug::IsInGameSmokeFireHeld() = false;
						int endAmmo = -1;
						if (auto* pWep = pPlayer_->GetWeaponInventory().GetCurrentWeapon())
							endAmmo = static_cast<int>(pWep->GetCurrentAmmo());
						const int fired = (stInGameSmoke_.iFireStartAmmo_ >= 0 && endAmmo >= 0)
							? (stInGameSmoke_.iFireStartAmmo_ - endAmmo)
							: -1;
						const double avgMs = stInGameSmoke_.dFireTotalMs_ / 89.0;
						char buf[160];
						sprintf_s(buf, "fire_burst_done shots=%d avg_ms=%.2f max_ms=%.2f", fired, avgMs, stInGameSmoke_.dFireMaxMs_);
						nsDebug::AppendInGameSmokeLog(buf);
					}
				}
				/* 2) 敵プール段階初期化＆更新が十分回った後にポーズ開閉を検証。*/
				else if (stInGameSmoke_.iFireFrames_ >= 90 && stInGameSmoke_.bLoggedDirector_ && fPlayTime_ >= 3.5f)
				{
					if (stInGameSmoke_.iPauseStage_ == 0)
					{
						char buf[128];
						sprintf_s(buf, "enemy_pool_and_update_ok play_time=%.2f", fPlayTime_);
						nsDebug::AppendInGameSmokeLog(buf);
						nsSystem::SetGamePaused(true);
						stInGameSmoke_.iPauseStage_ = 1;
						stInGameSmoke_.iPauseFrames_ = 0;
					}
					else if (stInGameSmoke_.iPauseStage_ == 2)
					{
						stInGameSmoke_.iPauseFrames_++;
						if (stInGameSmoke_.iPauseFrames_ >= 5)
						{
							nsDebug::AppendInGameSmokeLog("pause_close_ok");
							nsDebug::AppendInGameSmokeLog("PASS");
							stInGameSmoke_.iPauseStage_ = 3;
							g_gameLoop.m_isLoop = false;
						}
					}
				}
			}
		}


		void InGameScene::OnGameEvent(const nsEvent::GameEvent& stEvent)
		{
			/* 敵を倒した通知だけ数える。*/
			if (stEvent.enType_ != nsEvent::EnGameEvent::EnemyKilled)
				return;

			iKillCount_++;
		}


		void InGameScene::Render(RenderContext& rc)
		{
			/* 地面を描画する。*/
			//stGroundModel_.Draw(rc);

			/* ゴールの目印を描画する。*/
			stSafeRoomModel_.Draw(rc);

			if (enPhase_ == EnPhase::Playing)
				return;

			stCinematicOverlay_.Draw(rc);
			if (enPhase_ == EnPhase::Intro)
			{
				if (bDrawIntroText_)
				{
					stCinematicCaption_.Draw(rc);
					stSkipHint_.Draw(rc);
				}
			}
			else
			{
				stCinematicCaption_.Draw(rc);
			}
		}


		void InGameScene::BeginReturnToTitle()
		{
			/* 本編の片付けはシーン破棄（Loading 切替時）に任せ、先に戻り用ローディングへ進む。*/
			if (pPauseUI_ != nullptr)
				pPauseUI_->Deactivate();
			nsSystem::SetGamePaused(false);

			if (pGameFlow_ == nullptr)
				return;

			pGameFlow_->SetLoadingExit(EnLoadingExit::Title);
			pGameFlow_->ChangeSceneNow(EnSceneID::Loading);
		}


		void InGameScene::EnsureGameplayUi()
		{
			nsUI::InGameUIManager::CreateInstance();

			if (pHud_ == nullptr)
				pHud_ = NewGO<nsUI::InGameHud>(0, "inGameHud");

			if (pPauseUI_ == nullptr)
				pPauseUI_ = NewGO<nsUI::PauseUI>(0, "pauseUI");
		}


		void InGameScene::PushGameplayUiNotify()
		{
			if (pPlayer_ == nullptr)
				return;

			nsUI::InGameUIManager* pUiManager = nsUI::InGameUIManager::GetInstance();
			if (pUiManager == nullptr)
				return;

			/* プレイヤーHPバー。*/
			{
				const uint8_t playerMaxHP = pPlayer_->GetMaxHP();
				const uint8_t playerCurrentHP = pPlayer_->GetCurrentHP();

				HPBarNotify* hpBarNotify = new HPBarNotify();
				hpBarNotify->prayerMaxHP_ = playerMaxHP;
				hpBarNotify->prayerHP_ = playerCurrentHP;

				pUiManager->AddNotify(hpBarNotify);
			}

			/* 装備枠。*/
			{
				auto& weaponInventory = pPlayer_->GetWeaponInventory();
				const nsWeapon::Weapon* pMainWeapon = weaponInventory.GetWeapon(nsWeapon::EnWeaponSlot::Main);
				const nsWeapon::Weapon* pSubWeapon = weaponInventory.GetWeapon(nsWeapon::EnWeaponSlot::Sub);
				/* 二丁拳銃への統合後など、メイン枠が空でもUI更新を継続できるようにする。 */
				const uint8_t mainCurrentShots = pMainWeapon != nullptr ? pMainWeapon->GetCurrentAmmo() : 0;
				const uint16_t mainReserveShots = pMainWeapon != nullptr ? pMainWeapon->GetReserveAmmo() : 0;
				const uint8_t subCurrentShots = pSubWeapon != nullptr ? pSubWeapon->GetCurrentAmmo() : 0;
				const nsWeapon::EnWeaponType mainWeapon = pMainWeapon != nullptr ? pMainWeapon->GetType() : nsWeapon::EnWeaponType::Num;
				const nsWeapon::EnWeaponType subWeapon = pSubWeapon != nullptr ? pSubWeapon->GetType() : nsWeapon::EnWeaponType::Num;
				const nsWeapon::EnWeaponSlot aimingWeapon = weaponInventory.GetCurrentSlot();

				WeaponFrameNotify* weaponFrameNotify = new WeaponFrameNotify();
				weaponFrameNotify->changeMainWeapon_ = mainWeapon;
				weaponFrameNotify->changeSubWeapon_ = subWeapon;
				weaponFrameNotify->changeAimingWeapon_ = aimingWeapon;
				weaponFrameNotify->mainCurrentShots_ = mainCurrentShots;
				weaponFrameNotify->mainReserveShots_ = mainReserveShots;
				weaponFrameNotify->subCurrentShots_ = subCurrentShots;

				pUiManager->AddNotify(weaponFrameNotify);
			}

			pUiManager->Update();
		}


		void InGameScene::EnsureEnemyDirector()
		{
			if (pEnemyDirector_ != nullptr)
				return;

			pEnemyDirector_ = NewGO<nsDirector::EnemyDirector>(0, "enemyDirector");
			pEnemyDirector_->SetTarget(pPlayer_);
		}


		void InGameScene::TearDownWorld()
		{
			DeleteGO(pCinematicSound_);
			pCinematicSound_ = nullptr;

			/* カメラの傾きを戻す。*/
			if (g_camera3D != nullptr)
			{
				g_camera3D->SetUp(Vector3::AxisY);
				if (fBaseViewAngle_ > 0.0f)
					g_camera3D->SetViewAngle(fBaseViewAngle_);
			}

			/* エフェクトを片付ける。*/
			nsEffect::EffectList::SetActiveList(nullptr);
			stEffectList_.Clear();

			/* HP／武器枠 UI（GO）を消す。Deactivate だけでは残る。*/
			nsUI::InGameUIManager::DeleteInstance();

			/* 一人称腕は描画エンジン直登録なので、DeleteGO 前に外す。*/
			if (pPlayer_ != nullptr)
			{
				pPlayer_->HideVisuals();
				pPlayer_->ResetCachedEnemyDirector();
			}

			/* 敵の湧き係と敵本体。*/
			if (pEnemyDirector_ != nullptr)
			{
				pEnemyDirector_->DeleteAllEnemies();
				DeleteGO(pEnemyDirector_);
				pEnemyDirector_ = nullptr;
			}

			if (pPlayer_ != nullptr)
			{
				DeleteGO(pPlayer_);
				pPlayer_ = nullptr;
			}

			if (pStage_ != nullptr)
			{
				DeleteGO(pStage_);
				pStage_ = nullptr;
			}

			if (pHud_ != nullptr)
			{
				DeleteGO(pHud_);
				pHud_ = nullptr;
			}

			if (pPauseUI_ != nullptr)
			{
				DeleteGO(pPauseUI_);
				pPauseUI_ = nullptr;
			}

			if (pEventBus_ != nullptr)
				pEventBus_->Unsubscribe(&stEffectListener_);
			if (pEventBus_ != nullptr)
				pEventBus_->Unsubscribe(this);
			if (pEventBus_ != nullptr && pGameRule_ != nullptr)
				pEventBus_->Unsubscribe(pGameRule_);

			if (pGameRule_ != nullptr)
			{
				DeleteGO(pGameRule_);
				pGameRule_ = nullptr;
			}
			if (pEventBus_ != nullptr)
			{
				DeleteGO(pEventBus_);
				pEventBus_ = nullptr;
			}

			nsWeapon::Tracer::ClearPool();
			for (nsItem::PipeBomb* pPipeBomb : FindGOs<nsItem::PipeBomb>("pipeBomb"))
				DeleteGO(pPipeBomb);
			for (nsItem::Pickup* pPickup : FindGOs<nsItem::Pickup>("pickup"))
				DeleteGO(pPickup);
			if (auto* relic = FindGO<nsItem::Pickup>("valpurgisRelic"))
				DeleteGO(relic);

			stGroundCollider_.Release();

			nsSystem::SetGamePaused(false);
			nsSystem::SetCinematicActive(false);
			nsDebug::IsInGameSmokeFireHeld() = false;
		}


		void InGameScene::UpdateIntro(float fDeltaTime)
		{
			if (nsDebug::IsInGameSmokeTest() && !stInGameSmoke_.bLoggedIntroStart_)
			{
				stInGameSmoke_.bLoggedIntroStart_ = true;
				nsDebug::AppendInGameSmokeLog("intro_first_frame");
			}

			const float fPreviousTime = fPhaseTime_;
			fPhaseTime_ += fDeltaTime;
			if (fPreviousTime >= 0.2f && fPhaseTime_ < fIntroReturnTime_ &&
				nsData::InputObserver::Get().IsTrigger(nsData::EnAction::Confirm))
			{
				fPhaseTime_ = fIntroReturnTime_;
			}

			if (nsDebug::IsInGameSmokeTest() && !stInGameSmoke_.bLoggedIntroReturn_ && fPhaseTime_ >= fIntroReturnTime_)
			{
				stInGameSmoke_.bLoggedIntroReturn_ = true;
				nsDebug::AppendInGameSmokeLog("intro_return_phase");
			}

			if (fPhaseTime_ >= fIntroEndTime_)
			{
				if (nsDebug::IsInGameSmokeTest())
					nsDebug::AppendInGameSmokeLog("intro_end_enter");
				enPhase_ = EnPhase::Playing;
				bDrawIntroText_ = false;
				UpdateCamera();
				stSafeRoomModel_.SetRimLight(0.0f, 2.0f, vBeaconLightColor_);
				nsSystem::SetCinematicActive(false);
				EnsureGameplayUi();
				const auto& settings = nsData::GraphicsSetting::Get(); // レリックの配置と装備に使う難易度・解禁状態。
				if (pPlayer_ != nullptr && settings.IsValpurgisAllowed() && settings.IsValpurgisUnlocked())
					pPlayer_->GiveValpurgis();
				PushGameplayUiNotify();
				if (nsDebug::IsInGameSmokeTest())
					nsDebug::AppendInGameSmokeLog("intro_end_done");
				return;
			}

			float fFadeAlpha;
			if (fPhaseTime_ < fIntroReturnTime_)
			{
				UpdateIntroCamera();
				/* Start 直後の黒を短く開け、その後は従来どおり終盤で暗転する。*/
				const float fOpenBlack = SmoothStep(fPhaseTime_ / 0.08f);
				const float fCloseBlack = SmoothStep((fPhaseTime_ - fIntroFadeOutStart_) / (fIntroReturnTime_ - fIntroFadeOutStart_));
				fFadeAlpha = (1.0f - fOpenBlack) + fCloseBlack * fOpenBlack;
			}
			else
			{
				/* 暗転中に一人称へ戻し、視界が開いてから操作を渡す。*/
				UpdateCamera();
				fFadeAlpha = 1.0f - SmoothStep((fPhaseTime_ - fIntroReturnTime_) / (fIntroEndTime_ - fIntroReturnTime_));
			}

			const float fTextAlpha = fPhaseTime_ < fIntroReturnTime_
				? SmoothStep(fPhaseTime_ / 0.35f) * (1.0f - fFadeAlpha)
				: 0.0f;
			bDrawIntroText_ = (fTextAlpha > 0.001f);
			stCinematicCaption_.SetColor(1.0f, 0.93f, 0.77f, fTextAlpha);
			stSkipHint_.SetColor(0.85f, 0.85f, 0.85f, fTextAlpha);
			stCinematicOverlay_.SetMulColor({ 0.0f, 0.0f, 0.0f, fFadeAlpha });
			stCinematicOverlay_.Update();
		}


		void InGameScene::UpdateIntroCamera()
		{
			/* ステージは -Z 方向へ伸び、セーフルームの入口も通路側の +Z を向いている。*/
			const Vector3 vFlyoverStart = vPlayerStartPos_ + Vector3(0.0f, 2800.0f, 1100.0f);
			const Vector3 vFlyoverTarget = vPlayerStartPos_ + Vector3(0.0f, 100.0f, -1400.0f);
			/* 高さ約 2060 の格納庫を越えてから降り始める。*/
			const Vector3 vApproachStart = vSafeRoomPos_ + Vector3(0.0f, 2450.0f, 4400.0f);
			const Vector3 vApproachTarget = vSafeRoomPos_ + Vector3(0.0f, fSafeRoomMarkerHeight_, 2600.0f);
			const Vector3 vRoomCamera = vSafeRoomPos_ + Vector3(0.0f, 245.0f, 370.0f);
			const Vector3 vBeacon = vSafeRoomPos_ + Vector3(0.0f, fSafeRoomMarkerHeight_, 0.0f);
			Vector3 vPosition;
			Vector3 vTarget;
			if (fPhaseTime_ < fIntroFlyoverTime_)
			{
				const float fTravel = SmoothStep(fPhaseTime_ / fIntroFlyoverTime_);
				vPosition.Lerp(fTravel, vFlyoverStart, vApproachStart);
				vPosition.y += 1500.0f * 4.0f * fTravel * (1.0f - fTravel);
				vTarget.Lerp(fTravel, vFlyoverTarget, vApproachTarget);
			}
			else
			{
				/* 先に高さを落として、屋根の下の入口を通り、室内の目印へ寄る。*/
				const float fApproach = SmoothStep((fPhaseTime_ - fIntroFlyoverTime_) / (fIntroTravelTime_ - fIntroFlyoverTime_));
				vPosition.Lerp(fApproach, vApproachStart, vRoomCamera);
				vPosition.y = vApproachStart.y + (vRoomCamera.y - vApproachStart.y) * SmoothStep(fApproach * 1.5f);
				vTarget.Lerp(fApproach, vApproachTarget, vBeacon);
				stSafeRoomModel_.SetRimLight(1.2f * fApproach, 2.0f, vBeaconLightColor_);
			}

			g_camera3D->SetPosition(vPosition);
			g_camera3D->SetTarget(vTarget);
			g_camera3D->SetUp(Vector3::AxisY);
			g_camera3D->Update();
		}


		void InGameScene::BeginEnding(bool bWon)
		{
			pGameFlow_->SetMatchWon(bWon);
			pGameFlow_->SetMatchRecord(iKillCount_, fPlayTime_);

			enPhase_ = bWon ? EnPhase::Cleared : EnPhase::Died;
			fPhaseTime_ = 0.0f;
			nsSystem::SetCinematicActive(true);

			vEndingCameraStart_ = g_camera3D->GetPosition();
			vEndingTargetStart_ = g_camera3D->GetTarget();
			SetCenteredCaption(stCinematicCaption_, bWon ? L"セーフルーム到達" : L"死亡", 2.0f, fEndingCaptionY_);
			PlayCinematicSound(bWon ? enSoundKind_GameClear : enSoundKind_GameOver);
			UpdateEnding(0.0f);
		}


		void InGameScene::UpdateEnding(float fDeltaTime)
		{
			fPhaseTime_ += fDeltaTime;
			const bool bWon = enPhase_ == EnPhase::Cleared;
			const float fMove = SmoothStep(fPhaseTime_ / (bWon ? 0.55f : 0.7f));
			const Vector3 vStartLook = vEndingTargetStart_ - vEndingCameraStart_;
			const float fStartYaw = std::atan2(vStartLook.x, vStartLook.z);
			const float fStartPitch = std::atan2(vStartLook.y, std::hypot(vStartLook.x, vStartLook.z));
			float fYaw = fStartYaw;
			float fPitch = fStartPitch;
			float fRoll = 0.0f;
			Vector3 vCameraPos = vEndingCameraStart_;

			if (bWon)
			{
				/* 後ろ向きで到達しても、短い向きへ回って目印を見る。*/
				const Vector3 vToBeacon = vSafeRoomPos_ + Vector3(0.0f, fSafeRoomMarkerHeight_, 0.0f) - vCameraPos;
				const float fBeaconDistance = std::hypot(vToBeacon.x, vToBeacon.z);
				if (fBeaconDistance > 1.0f)
				{
					const float fBeaconYaw = std::atan2(vToBeacon.x, vToBeacon.z);
					fYaw += std::remainder(fBeaconYaw - fStartYaw, Math::DegToRad(360.0f)) * fMove;
					fPitch += (std::atan2(vToBeacon.y, fBeaconDistance) - fStartPitch) * fMove;
				}
				stSafeRoomModel_.SetRimLight(2.0f + fMove, 2.0f, vBeaconLightColor_);
			}
			else
			{
				const float fGroundViewHeight = pPlayer_->GetPosition().y + 26.0f;
				vCameraPos.y += ((std::min)(vEndingCameraStart_.y, fGroundViewHeight) - vEndingCameraStart_.y) * fMove;
				fPitch += (Math::DegToRad(-20.0f) - fStartPitch) * fMove;
				fRoll = Math::DegToRad(38.0f) * fMove;
			}

			const float fFlat = std::cos(fPitch);
			const Vector3 vLook = { std::sin(fYaw) * fFlat, std::sin(fPitch), std::cos(fYaw) * fFlat };
			g_camera3D->SetPosition(vCameraPos);
			g_camera3D->SetTarget(vCameraPos + vLook * 100.0f);
			g_camera3D->SetUp(MakeCameraUp(vLook, fRoll));
			g_camera3D->Update();

			const float fFadeStart = bWon ? 1.15f : 0.6f;
			const float fBlack = SmoothStep((fPhaseTime_ - fFadeStart) / (fEndingTime_ - fFadeStart));
			const float fTextAlpha = SmoothStep((fPhaseTime_ - 0.15f) / 0.3f)
				* (1.0f - SmoothStep((fPhaseTime_ - 1.45f) / (fEndingTime_ - 1.45f)));
			if (bWon && fPhaseTime_ < 0.45f)
			{
				const float fFlash = 0.22f * (1.0f - SmoothStep(fPhaseTime_ / 0.45f));
				stCinematicOverlay_.SetMulColor({ 1.0f, 0.82f, 0.5f, fFlash });
			}
			else
			{
				stCinematicOverlay_.SetMulColor({ 0.0f, 0.0f, 0.0f, fBlack });
			}
			stCinematicOverlay_.Update();
			stCinematicCaption_.SetColor(bWon ? Vector4(1.0f, 0.85f, 0.47f, fTextAlpha)
				: Vector4(1.0f, 0.32f, 0.29f, fTextAlpha));

			if (fPhaseTime_ >= fEndingTime_)
				pGameFlow_->ChangeScene(EnSceneID::Result);
		}


		void InGameScene::PlayCinematicSound(int iSoundKind)
		{
			if (g_soundEngine == nullptr || !g_soundEngine->GetWaveFileBank().FindWaveFile(iSoundKind))
				return;

			DeleteGO(pCinematicSound_);
			pCinematicSound_ = NewGO<SoundSource>(0);
			pCinematicSound_->Init(iSoundKind);
			pCinematicSound_->SetVolume(g_soundEngine->GetSeVolume());
			pCinematicSound_->Play(false);
		}


		void InGameScene::InitCamera()
		{
			/* 起動時の画角を保存しておく。*/
			fBaseViewAngle_ = Math::DegToRad(nsData::GraphicsSetting::Get().GetFOV());
			g_camera3D->SetViewAngle(fBaseViewAngle_);

			/* ニアとファーを設定する。*/
			g_camera3D->SetNear(1.0f);
			g_camera3D->SetFar(10000.0f);
		}


		void InGameScene::UpdateViewModeSwitch()
		{
			/* プレイヤーが無ければ切り替えられない。*/
			if (pPlayer_ == nullptr)
				return;

			/* 視点切り替えキーの押下を検知する。*/
			const bool bPressViewKey = nsData::InputObserver::Get().IsTrigger(nsData::EnAction::ViewMode);

			/* 押した瞬間だけ切り替える。*/
			if (bPressViewKey && !bPrevViewKey_)
			{
				bIsThirdPersonView_ = !bIsThirdPersonView_;

				/* 三人称にすると体が描かれ、銃が右手のボーンへ移る。*/
				pPlayer_->SetViewMode(bIsThirdPersonView_
					? nsActor::EnViewMode::ThirdPerson
					: nsActor::EnViewMode::FirstPerson);
			}

			/* 次フレーム判定用に今の状態を残す。*/
			bPrevViewKey_ = bPressViewKey;
		}


		void InGameScene::UpdateCamera()
		{
			/* プレイヤーが無ければ何もしない。*/
			if (pPlayer_ == nullptr)
				return;

			/* 目の位置(歩きの上下動を含む)。射撃の起点と同じ値をプレイヤーから受け取る。*/
			const Vector3 vEyePos = pPlayer_->GetEyePosition();

			/* 視線方向(旋回角の水平前方)。*/
			const Vector3 vLook = pPlayer_->GetLookDirection();

			if (bIsThirdPersonView_)
			{
				/*
				 * 他人から見た姿を確認するため、後ろへ引いて胸のあたりを見る。
				 * 距離はモデルの実際の大きさから決めるので、モデルを差し替えても画面に収まる。
				 */
				float fBodySize = pPlayer_->GetBodyModelSize();
				if (fBodySize <= 0.0f)
					fBodySize = fThirdPersonMinSize_;

				Vector3 vLookPos = pPlayer_->GetPosition();
				vLookPos.y += fBodySize * fThirdPersonLookRate_;

				/* 上下を向いてもカメラが地面へ潜らないよう、引く向きは水平だけにする。*/
				Vector3 vBack = { vLook.x, 0.0f, vLook.z };
				vBack.Normalize();

				Vector3 vCameraPos = vLookPos - vBack * (fBodySize * fThirdPersonBackRate_);
				vCameraPos.y += fBodySize * fThirdPersonUpRate_;

				g_camera3D->SetPosition(vCameraPos);
				g_camera3D->SetTarget(vLookPos);
			}
			else
			{
				g_camera3D->SetPosition(vEyePos);
				g_camera3D->SetTarget(vEyePos + vLook * 100.0f);
			}

			/* 歩きと横移動に合わせてカメラをわずかに傾ける。*/
			g_camera3D->SetUp(MakeCameraUp(vLook, pPlayer_->GetViewRoll()));

			/* 覗き込むほど画角を狭めて、拡大されたように見せる。*/
			const float fAdsRate = pPlayer_->GetAdsRate();
			const float fZoomRate = 1.0f + (pPlayer_->GetAdsZoomRate() - 1.0f) * fAdsRate;
			const bool bSlideFov = nsData::GraphicsSetting::Get().GetCamera().IsON(nsData::CameraItem::SlideFov); // ヴァルプルギスの画角演出を有効にするか。
			g_camera3D->SetViewAngle(fBaseViewAngle_ * fZoomRate + (bSlideFov ? pPlayer_->GetValpurgis().GetFovOffset() : 0.0f));

			g_camera3D->Update();
		}


		void InGameScene::UpdateResultJudge()
		{
			/* プレイヤーが無ければ判定できない。*/
			if (pPlayer_ == nullptr)
				return;

			/* --- センサ: 状況をイベントとして発行する(各種一度だけ) --- */
			if (pEventBus_ != nullptr && !nsSystem::IsGamePaused())
			{
				/* セーフルームの床の高さまで考慮して到達を判定する。*/
				if (!bReachPublished_)
				{
					Vector3 vToGoal = vSafeRoomPos_ - pPlayer_->GetPosition();
					const bool bAtRoomHeight = std::abs(vToGoal.y) <= fSafeRoomHeightTolerance_;
					vToGoal.y = 0.0f;
					if (bAtRoomHeight && vToGoal.Length() <= fSafeRoomRadius_)
					{
						pEventBus_->Publish({ nsEvent::EnGameEvent::PlayerReachedSafeRoom });
						bReachPublished_ = true;
					}
				}

				/*
				 * プレイヤーの死亡宣言は Player 側が生命状態(ダウン→出血→死亡)に基づいて
				 * EventBus へ発行する。ここでは検知しない(HP0=即敗北にしないため)。
				 */
			}

			if (pGameRule_ != nullptr && pGameRule_->IsOver() && pGameFlow_ != nullptr)
				BeginEnding(pGameRule_->IsWin());
		}

		void InGameScene::CreatePlayer()
		{
			/* プレイヤーが無ければ生成する。*/
			pPlayer_ = FindGO<nsActor::Player>("player");
			if (pPlayer_ == nullptr)
				pPlayer_ = NewGO<nsActor::Player>(0, "player");

			/* 開始地点から奥へ向いた状態にして、演出のあとそのまま前進できるようにする。*/
			pPlayer_->SetPosition(vPlayerStartPos_);
			const Vector3 vToSafeRoom = vSafeRoomPos_ - vPlayerStartPos_;
			const float fStartYaw = std::atan2(vToSafeRoom.x, vToSafeRoom.z);
			pPlayer_->AddCameraYaw(fStartYaw - pPlayer_->GetCameraYaw());
		}


		void InGameScene::SpawnPickups()
		{
			/*
			 * 置く場所も中身も毎回抽選するので、ニューゲームのたびに落ちている銃が変わる。
			 * どの区画に何を何個置くかは配置表で決める(リビルドは要らない)。
			 */
			stPickupSpawner_.Spawn(sPickupSpawnFilePath_);
		}
	}
}
