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
#include "GraphicsSetting.h" //! 別ソリューション。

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
	const char* sGoalBeaconModelPath_ = "Assets/modelData/preset/VolumePointLight.tkm";	//! ゴール目印(発光球)。
	const float fSafeRoomMarkerScale_ = 80.0f;						//! ゴール目印の拡大率(遠くからでも見える大きさ)。
	const float fSafeRoomMarkerHeight_ = 120.0f;					//! ゴール目印を目線あたりに浮かせる高さ。
	const char* sPickupSpawnFilePath_ = "Assets/data/pickupSpawn_stage1.tsv";	//! 銃と物資の配置表(射撃場と同じステージなので同じ表を使う)。
}


namespace nsApp
{
	namespace nsScene
	{
		InGameScene::~InGameScene()
		{
			/* カメラの傾きを戻す(g_camera3Dは他のシーンと共用なので傾いたままにしない)。*/
			g_camera3D->SetUp(Vector3::AxisY);

			/* 画角も戻す。覗き込んだまま抜けると、次のシーンがズームしたままになる。*/
			if (fBaseViewAngle_ > 0.0f)
				g_camera3D->SetViewAngle(fBaseViewAngle_);

			/* エフェクトを片付け、リストを無効化する。*/
			nsEffect::EffectList::SetActiveList(nullptr);
			stEffectList_.Clear();

			/** インゲームのUIを削除 */
			nsUI::InGameUIManager::DeleteInstance();

			/* 敵の湧き係を破棄する(以降の生成を止める)。*/
			/* スポナーを破棄する。*/
			if (pEnemyDirector_ != nullptr)
			{
				pEnemyDirector_->DeleteAllEnemies();
				DeleteGO(pEnemyDirector_);
				pEnemyDirector_ = nullptr;
			}

			/* 生成したプレイヤーを破棄する。*/
			if (pPlayer_ != nullptr)
			{
				DeleteGO(pPlayer_);
				pPlayer_ = nullptr;
			}

			/** ステージ破棄 */
			if (pStage_ != nullptr)
			{
				DeleteGO(pStage_);
				pStage_ = nullptr;
			}

			/* HUDを破棄する。*/
			if (pHud_ != nullptr)
			{
				DeleteGO(pHud_);
				pHud_ = nullptr;
			}

			/* ポーズメニューを破棄する。*/
			if (pPauseUI_ != nullptr)
			{
				DeleteGO(pPauseUI_);
				pPauseUI_ = nullptr;
			}

			/* エフェクト再生係の購読を解除する。*/
			if (pEventBus_ != nullptr)
				pEventBus_->Unsubscribe(&stEffectListener_);

			/* 戦績を数えるための購読も解除する。*/
			if (pEventBus_ != nullptr)
				pEventBus_->Unsubscribe(this);

			/* ルールをバスから購読解除してから、ルール・バスを破棄する(解放後アクセス防止)。*/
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

			/*
			 * シーンをまたいで残らないよう、撃った弾筋と投げたパイプ爆弾も片付ける。
			 * 爆弾は敵の追跡対象になっているが、敵も一緒に消しているので指され続けることはない。
			 */
			for (nsWeapon::Tracer* pTracer : FindGOs<nsWeapon::Tracer>("tracer"))
				DeleteGO(pTracer);
			for (nsItem::PipeBomb* pPipeBomb : FindGOs<nsItem::PipeBomb>("pipeBomb"))
				DeleteGO(pPipeBomb);

			/* 撒いた物資と、持ち替えで落とした銃も片付ける(次の試合で二重に並ばないように)。*/
			for (nsItem::Pickup* pPickup : FindGOs<nsItem::Pickup>("pickup"))
				DeleteGO(pPickup);

			/*
			 * 地面のコライダを物理ワールドから取り除く。
			 * PhysicsStaticObject はデストラクタで剛体を外さないため、
			 * ここで明示的に解放しないと解放済みの剛体が物理ワールドに残ってしまう。
			 */
			stGroundCollider_.Release();
		}


		bool InGameScene::Start()
		{
			/* シーン開始時はポーズを解除しておく(前回のポーズが残らないように)。*/
			nsSystem::SetGamePaused(false);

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

			/** インゲームのUIを生成 */
			nsUI::InGameUIManager::CreateInstance();			

			/* 戦績を数えるため、シーン自身も通知を購読する。*/
			pEventBus_->Subscribe(this);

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

			/* ゴール(セーフルーム)の目印を置く。ここへ到達で勝利。発光球を目線高さに浮かせて視認性を確保する。*/
			stSafeRoomModel_.Init(sGoalBeaconModelPath_, nullptr, 0, enModelUpAxisY);
			stSafeRoomModel_.SetScale(Vector3(fSafeRoomMarkerScale_, fSafeRoomMarkerScale_, fSafeRoomMarkerScale_));
			{
				Vector3 vMarkerPos = vSafeRoomPos_;
				vMarkerPos.y += fSafeRoomMarkerHeight_;
				stSafeRoomModel_.SetPosition(vMarkerPos);
			}
			stSafeRoomModel_.Update();


			/* ステージ全体へ銃と物資を撒く。床に合わせるレイを使うので、ステージの当たり判定を登録した後に呼ぶ。*/
			SpawnPickups();

			/* プレイヤーを生成する。*/
			CreatePlayer();

			/* 敵の湧き係(EnemyDirector)を生成する。時間・同時数上限に応じて雑魚敵を湧かせ続ける。*/
			pEnemyDirector_ = NewGO<nsDirector::EnemyDirector>(0, "enemyDirector");
			pEnemyDirector_->SetTarget(pPlayer_);

			/* HUDを生成する(毎フレーム player を参照して数値を表示)。*/
			pHud_ = NewGO<nsUI::InGameHud>(0, "inGameHud");

			/* ポーズメニューを作成する。*/
			pPauseUI_ = NewGO<nsUI::PauseUI>(0, "pauseUI");

			/* 生成直後のプレイヤー位置へカメラを合わせる。*/
			UpdateCamera();
			return true;
		}


		void InGameScene::Update()
		{
			/* ポーズ中はゲームを止める。*/
			if (nsSystem::IsGamePaused())
			{
				/* ポーズ中はポーズメニューを更新する。*/
				if (pPauseUI_ != nullptr)
				{
					/* ポーズメニューのコマンドを取得する。*/
					const nsUI::EnPauseCommand command = pPauseUI_->PopCommand();
					if (command == nsUI::EnPauseCommand::Title && pGameFlow_ != nullptr)
					{
						/* タイトルへ戻るときはポーズを解除してからシーン遷移する。*/
						nsSystem::SetGamePaused(false);
						pGameFlow_->ChangeScene(EnSceneID::Title);
					}
				}
				return;
			}

			/* 遊んでいる時間を数える(戦績に使う)。*/
			fPlayTime_ += g_gameTime->GetFrameDeltaTime();

			/* 再生中エフェクトの寿命を進める。*/
			stEffectList_.Update(g_gameTime->GetFrameDeltaTime());

			/** インゲームのUIを更新 */
			nsUI::InGameUIManager::GetInstance()->Update();

			/** 各UIに情報を引き渡す */
			{
				/** プレイヤーHPバー */
				{
					const uint8_t playerMaxHP = pPlayer_->GetMaxHP();		//プレイヤーの最大HPを取得
					const uint8_t playerCurrentHP = pPlayer_->GetCurrentHP();	//プレイヤーの現在HPを取得

					HPBarNotify* hpBarNotify = new HPBarNotify();
					hpBarNotify->prayerMaxHP_ = playerMaxHP;
					hpBarNotify->prayerHP_ = playerCurrentHP;

					nsUI::InGameUIManager::GetInstance()->AddNotify(hpBarNotify);
				}

				/** 装備枠 */
				{
					auto& weaponInventory = pPlayer_->GetWeaponInventory();
					const nsWeapon::Weapon* pMainWeapon = weaponInventory.GetWeapon(nsWeapon::EnWeaponSlot::Main);
					const nsWeapon::Weapon* pSubWeapon = weaponInventory.GetWeapon(nsWeapon::EnWeaponSlot::Sub);
					/* 二丁拳銃への統合後など、メイン枠が空でもUI更新を継続できるようにする。 */
					const uint8_t mainCurrentShots = pMainWeapon != nullptr ? pMainWeapon->GetCurrentAmmo() : 0;	//メイン武器マガジン内弾数
					const uint16_t mainReserveShots = pMainWeapon != nullptr ? pMainWeapon->GetReserveAmmo() : 0;	//メイン武器予備弾数
					const uint8_t subCurrentShots = pSubWeapon != nullptr ? pSubWeapon->GetCurrentAmmo() : 0;	//サブ武器マガジン内弾数
					const nsWeapon::EnWeaponType mainWeapon = pMainWeapon != nullptr ? pMainWeapon->GetType() : nsWeapon::EnWeaponType::Num;	//メイン武器
					const nsWeapon::EnWeaponType subWeapon = pSubWeapon != nullptr ? pSubWeapon->GetType() : nsWeapon::EnWeaponType::Num;	//サブ武器
					const nsWeapon::EnWeaponSlot aimingWeapon = pPlayer_->GetWeaponInventory().GetCurrentSlot();	//構えている武器種を取得
					
					WeaponFrameNotify* weaponFrameNotify = new WeaponFrameNotify();
					weaponFrameNotify->changeMainWeapon_ = mainWeapon;
					weaponFrameNotify->changeSubWeapon_ = subWeapon;
					weaponFrameNotify->changeAimingWeapon_ = aimingWeapon;
					weaponFrameNotify->mainCurrentShots_ = mainCurrentShots;
					weaponFrameNotify->mainReserveShots_ = mainReserveShots;
					weaponFrameNotify->subCurrentShots_ = subCurrentShots;

					nsUI::InGameUIManager::GetInstance()->AddNotify(weaponFrameNotify);
				}
			}

			/* 一人称と三人称を切り替える(デバッグ用)。*/
			UpdateViewModeSwitch();

			/* カメラをプレイヤーへ追従させる。*/
			UpdateCamera();

			/* 勝敗判定(到達=勝ち/死亡=負け)。*/
			UpdateResultJudge();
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
			g_camera3D->SetViewAngle(fBaseViewAngle_ * fZoomRate);

			g_camera3D->Update();
		}


		void InGameScene::UpdateResultJudge()
		{
			/* プレイヤーが無ければ判定できない。*/
			if (pPlayer_ == nullptr)
				return;

			/* --- センサ: 状況をイベントとして発行する(各種一度だけ) --- */
			if (pEventBus_ != nullptr)
			{
				/* セーフルーム到達(高さ無視の水平距離)。*/
				if (!bReachPublished_)
				{
					Vector3 vToGoal = vSafeRoomPos_ - pPlayer_->GetPosition();
					vToGoal.y = 0.0f;
					if (vToGoal.Length() <= fSafeRoomRadius_)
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

			/* --- 橋渡し: 勝敗管理が決着していればリザルトへ遷移予約する --- */
			if (!bResultRequested_ && pGameRule_ != nullptr && pGameRule_->IsOver() && pGameFlow_ != nullptr)
			{
				pGameFlow_->SetMatchWon(pGameRule_->IsWin());
				pGameFlow_->SetMatchRecord(iKillCount_, fPlayTime_);
				pGameFlow_->ChangeScene(EnSceneID::Result);
				bResultRequested_ = true;
			}
		}

		void InGameScene::CreatePlayer()
		{
			/* プレイヤーが無ければ生成する。*/
			pPlayer_ = FindGO<nsActor::Player>("player");
			if (pPlayer_ == nullptr)
				pPlayer_ = NewGO<nsActor::Player>(0, "player");

			/* プレイヤーの位置を開始位置にする。*/
			pPlayer_->SetPosition(vPlayerStartPos_);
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
