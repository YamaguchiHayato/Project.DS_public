#include "stdafx.h"
#include "GraphicsSetting.h"
#include "DebugShootingRangeScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/Actor/Character/Player/Player.h"
#include "Src/Event/EventBus.h"
#include "Src/UI/InGameHud.h"
#include "Src/Item/Pickup.h"
#include "Src/Item/PipeBomb.h"
#include "Src/Director/EnemySpawner.h"
#include "Src/Director/EnemySpawnSetting.h"
#include "Src/Item/PickupSpawner.h"
#include "Tracer.h"

namespace
{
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


	const float fEyeHeight_ = 160.0f;
	const char* sStageModelPath_ = "Assets/modelData/stage/FirstStage/firstStage.tkm";			//! ステージモデル
	const char* sStageCollisionModelPath_ = "Assets/modelData/stage/FirstStage/firstStageCollision.tkm";	//! ステージの当たり判定用モデル
	const char* sStageGroundModelPath_ = "Assets/modelData/stage/FirstStage/Ground.tkm";				//! 地面モデル

	const Vector3 vHintFontPos_ = { -450.0f, 450.0f, 0.0f };
	const int iViewModeKey_ = 'T';				//! 一人称/三人称を切り替えるキー。
	const int iReviveKey_ = VK_F5;				//! ダウンから復帰させるキー(ソロでは救助されないので手で起こす)。
	const int iDamageKey_ = VK_F6;				//! 自分に30ダメージを与えるキー(一時体力・負傷歩行・ダウンの確認用)。
	const int iRestockKey_ = VK_F7;				//! アイテムを補充するキー(メディキット・鎮痛剤を試し直す)。
	const int iDebugDamage_ = 30;				//! F6で受けるダメージ。
	/*
	 * 三人称カメラの寄り引きは、モデルの実際の表示サイズに対する倍率で決める。
	 * 固定の距離にすると、モデルを差し替えて大きさが変わったとき画面から外れてしまうため。
	 */
	const float fThirdPersonBackRate_ = 2.2f;		//! カメラを後ろへ引く距離(モデルの大きさに対する倍率)。
	const float fThirdPersonUpRate_ = 0.5f;			//! カメラを持ち上げる高さ(同上)。
	const float fThirdPersonLookRate_ = 0.55f;		//! 注視点の高さ(同上。胸のあたり)。
	const float fThirdPersonMinSize_ = 50.0f;		//! モデルを測れなかったときに使う大きさ。
	const float fStageScale_ = 150.0f;

	/*
	 * 屋内ボリューム(屋内だけ暗くする箱)は、シーン全体で1つの設定になった。
	 * 場所と暗さは Assets/data/Lighting/overcast.json の indoorVolumes で決める(建物ごとに1つ)。
	 * ここで個別に指定すると、ステージだけ暗くてキャラや手に持った銃が明るいままになる。
	 */

	/* 手前中央。敵とは離す。*/
	const Vector3 vPlayerSpawn_ = { 0.0f, 300.0f, -600.0f };

	/* 拾える物資の配置表。どこに何を置くかはすべてこのファイルで決める。*/
	const char* sPickupSpawnFilePath_ = "Assets/data/pickupSpawn_stage1.tsv"; //! 物資配置表のファイルパス。

	/* TSVファイルを読み込む。*/
	const char* sEnemySpawnFilePath_ = "Assets/data/enemySpawn_stage1.tsv"; //! 敵配置表のファイルパス。
}


namespace nsApp
{
	namespace nsScene
	{
		DebugShootingRangeScene::~DebugShootingRangeScene()
		{
			/* カメラの傾きを戻す(g_camera3Dは他のシーンと共用なので傾いたままにしない)。*/
			g_camera3D->SetUp(Vector3::AxisY);

			/* 画角も戻す。覗き込んだまま抜けると、次のシーンがズームしたままになる。*/
			if (fBaseViewAngle_ > 0.0f)
				g_camera3D->SetViewAngle(fBaseViewAngle_);

			stEnemyPool_.DeleteAll();

			/* 拾われずに残っている物資(入れ替えで落とした銃も含む)と、投げたパイプ爆弾を消す。*/
			for (nsItem::Pickup* pPickup : FindGOs<nsItem::Pickup>("pickup"))
				DeleteGO(pPickup);
			for (nsItem::PipeBomb* pPipeBomb : FindGOs<nsItem::PipeBomb>("pipeBomb"))
				DeleteGO(pPipeBomb);

			/* 撃った弾筋のプールもシーンごと片付ける。*/
			nsWeapon::Tracer::ClearPool();

			if (pPlayer_ != nullptr)
			{
				DeleteGO(pPlayer_);
				pPlayer_ = nullptr;
			}

			/* HUDは通知の購読を解除してから、配達役を消す。*/
			if (pHud_ != nullptr)
			{
				DeleteGO(pHud_);
				pHud_ = nullptr;
			}

			if (pEventBus_ != nullptr)
			{
				DeleteGO(pEventBus_);
				pEventBus_ = nullptr;
			}

			for (nsDirector::EnemySpawner* pSpawner : vecSpawners_)
				DeleteGO(pSpawner);
			vecSpawners_.clear();
		}


		bool DebugShootingRangeScene::Start()
		{
			InitCamera();

			/* ステージモデルを読み込み */
			stStageModel_.Init(sStageModelPath_, nullptr, 0, enModelUpAxisZ);
			stStageModel_.SetScale(Vector3(fStageScale_, fStageScale_, fStageScale_));
			stStageModel_.SetPosition(Vector3::Zero);
			stStageModel_.SetRotation(Quaternion::Identity);
			stStageModel_.Update();

			/* ステージの当たり判定用モデルを読み込み */
			stStageCollisionModel_.Init(sStageCollisionModelPath_, nullptr, 0, enModelUpAxisZ);
			stStageCollisionModel_.SetScale(Vector3(fStageScale_, fStageScale_, fStageScale_));
			stStageCollisionModel_.SetPosition(Vector3::Zero);
			stStageCollisionModel_.SetRotation(Quaternion::Identity);
			stStageCollisionModel_.Update();

			/* ステージの地面モデルを読み込み */
			stStageGroundModel_.Init(sStageGroundModelPath_, nullptr, 0, enModelUpAxisZ);
			stStageGroundModel_.SetScale(Vector3(fStageScale_, fStageScale_, fStageScale_));
			stStageGroundModel_.SetPosition(Vector3::Zero);
			stStageGroundModel_.SetRotation(Quaternion::Identity);
			stStageGroundModel_.Update();

			/* PhysicsStaticObject を作り直す。 */
			/* ステージモデル */
			stModelCollider_.Release();
			stModelCollider_.CreateFromModel(stStageCollisionModel_.GetModel(), stStageCollisionModel_.GetModel().GetWorldMatrix());
			/** ステージの地面 */
			stGroundCollider_.Release();
			stGroundCollider_.CreateFromModel(stStageGroundModel_.GetModel(), stStageGroundModel_.GetModel().GetWorldMatrix());

			/* 通知の配達役。プレイヤーが FindGO で見つけて命中・被弾を流し、HUDが受け取る。*/
			pEventBus_ = NewGO<nsEvent::EventBus>(0, "eventBus");

			/* プレイヤーを生成する。 */
			pPlayer_ = NewGO<nsActor::Player>(0, "player");
			pPlayer_->SetPosition(vPlayerSpawn_);

			/* 本番と同じHUD。体力バー・アイテムスロット・ダウン表示を射撃場で確かめられる。*/
			pHud_ = NewGO<nsUI::InGameHud>(0, "inGameHud");

			/* 的役の敵を奥に配置する。 */
			SpawnTargetEnemies();

			/* 拾える物資を手前に並べる。*/
			SpawnPickups();

			/* ヒントを描画する。 */
			stHintFont_.SetPosition(vHintFontPos_);
			stHintFont_.SetScale(1.0f);
			stHintFont_.SetColor(1.0f, 1.0f, 1.0f, 1.0f);
			stHintFont_.SetText(L"SHOOTING RANGE  ESC BACK  T VIEW(1st/3rd)  F5 REVIVE  F6 DAMAGE  F7 RESTOCK");

			/* 前フレームのキー状態を取る。 */
			bWasPressEsc_ = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
			bWasPressViewKey_ = (GetAsyncKeyState(iViewModeKey_) & 0x8000) != 0;
			bWasPressReviveKey_ = (GetAsyncKeyState(iReviveKey_) & 0x8000) != 0;
			bWasPressDamageKey_ = (GetAsyncKeyState(iDamageKey_) & 0x8000) != 0;
			bWasPressRestockKey_ = (GetAsyncKeyState(iRestockKey_) & 0x8000) != 0;
			UpdateCamera();
			return true;
		}


		void DebugShootingRangeScene::Update()
		{
			/* 今フレームのESC状態を取る。*/
			const bool bPressEsc = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;

			/* ESCを押した瞬間だけDebug選択へ戻る。*/
			if (bPressEsc && !bWasPressEsc_)
				pGameFlow_->ChangeScene(EnSceneID::Debug);

			/* 次フレーム判定用に今の状態を残す。*/
			bWasPressEsc_ = bPressEsc;

			/* カメラをプレイヤーへ追従させる。*/
			UpdateCamera();

			/* デバッグ用の処理はまとめてここで回す。*/
			UpdateViewModeSwitch();
			UpdateDebugHealthCommand();
			UpdateDebugHint();
		}


		void DebugShootingRangeScene::UpdateDebugHealthCommand()
		{
			/* プレイヤーが無ければ何もできない。*/
			if (pPlayer_ == nullptr)
				return;

			const bool bPressRevive = (GetAsyncKeyState(iReviveKey_) & 0x8000) != 0;
			const bool bPressDamage = (GetAsyncKeyState(iDamageKey_) & 0x8000) != 0;
			const bool bPressRestock = (GetAsyncKeyState(iRestockKey_) & 0x8000) != 0;

			/* F5: ダウンから復帰させる(味方に起こしてもらった扱い)。*/
			if (bPressRevive && !bWasPressReviveKey_)
				pPlayer_->Revive();

			/* F6: 自分に一定のダメージ。一時体力から先に削られ、恒久HPが尽きるとダウンする。*/
			if (bPressDamage && !bWasPressDamageKey_)
				pPlayer_->ApplyDamage(iDebugDamage_);

			/* F7: 落ちている物資の代わりに、メディキットと鎮痛剤を手に入れる。*/
			if (bPressRestock && !bWasPressRestockKey_)
				pPlayer_->DebugRestockItems();

			/* 次フレーム判定用に今の状態を残す。*/
			bWasPressReviveKey_ = bPressRevive;
			bWasPressDamageKey_ = bPressDamage;
			bWasPressRestockKey_ = bPressRestock;
		}


		void DebugShootingRangeScene::UpdateViewModeSwitch()
		{
			/* プレイヤーが無ければ切り替えられない。*/
			if (pPlayer_ == nullptr)
				return;

			const bool bPressViewKey = (GetAsyncKeyState(iViewModeKey_) & 0x8000) != 0;

			/* 押した瞬間だけ切り替える。*/
			if (bPressViewKey && !bWasPressViewKey_)
			{
				bIsThirdPersonView_ = !bIsThirdPersonView_;

				/* 三人称にすると体が描かれ、銃が右手のボーンへ移る。*/
				pPlayer_->SetViewMode(bIsThirdPersonView_
					? nsActor::EnViewMode::ThirdPerson
					: nsActor::EnViewMode::FirstPerson);
			}

			/* 次フレーム判定用に今の状態を残す。*/
			bWasPressViewKey_ = bPressViewKey;
		}


		void DebugShootingRangeScene::UpdateDebugHint()
		{
			/* プレイヤーが無ければ出す値が無い。*/
			if (pPlayer_ == nullptr)
				return;

			/*
			 * いまの視点と、体モデルの実測サイズを画面に出す。
			 * キーが効いているかと、モデルの大きさが想定(目線の高さ)と合っているかをここで確かめる。
			 */
			const Vector3& vGunPos = pPlayer_->GetWeaponViewPosition();
			const Vector3& vPlayerPos = pPlayer_->GetPosition();

			swprintf_s(wcHint_, L"T VIEW=%s  eye=%.1f  F5 REVIVE  F6 DMG  F7 ITEM  revive=%d  gun(%.0f,%.0f,%.0f) ply(%.0f,%.0f,%.0f)",
				bIsThirdPersonView_ ? L"3rd" : L"1st",
				pPlayer_->GetEyePosition().y - vPlayerPos.y,
				pPlayer_->GetReviveCount(),
				vGunPos.x, vGunPos.y, vGunPos.z,
				vPlayerPos.x, vPlayerPos.y, vPlayerPos.z);

			stHintFont_.SetText(wcHint_);
		}


		void DebugShootingRangeScene::Render(RenderContext& rc)
		{
			/* ステージを描画する。*/
			stStageModel_.Draw(rc);
			/* 地面を描画する。*/
			stStageGroundModel_.Draw(rc);

			/* ヒントを描画する。*/
			stHintFont_.Draw(rc);
		}


		void DebugShootingRangeScene::InitCamera()
		{
			/* 覗き込みで倍率を掛けるため、もとの画角を覚えておく。*/
			fBaseViewAngle_ = Math::DegToRad(nsData::GraphicsSetting::Get().GetFOV());

			/* ニアクリップ・ファークリップを設定する。*/
			g_camera3D->SetNear(1.0f);
			g_camera3D->SetFar(10000.0f);
		}


		void DebugShootingRangeScene::UpdateCamera()
		{
			/* プレイヤーが無ければ何もしない。*/
			if (pPlayer_ == nullptr)
				return;

			/* 目の位置(歩きの上下動を含む)。射撃の起点と同じ値をプレイヤーから受け取る。*/
			const Vector3 vEyePos = pPlayer_->GetEyePosition();

			/* 視線方向(プレイヤーの前方)。*/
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

			/*
			 * 覗き込むほど画角を狭めて、拡大されたように見せる。
			 * 本番(InGameScene)と同じ式にしてあるので、ここで詰めた adsZoomRate が
			 * そのまま本番の見え方になる。
			 */
			const float fAdsRate = pPlayer_->GetAdsRate();
			const float fZoomRate = 1.0f + (pPlayer_->GetAdsZoomRate() - 1.0f) * fAdsRate;
			const bool bSlideFov = nsData::GraphicsSetting::Get().GetCamera().IsON(nsData::CameraItem::SlideFov); // ヴァルプルギスの画角演出を有効にするか。
			g_camera3D->SetViewAngle(fBaseViewAngle_ * fZoomRate + (bSlideFov ? pPlayer_->GetValpurgis().GetFovOffset() : 0.0f));

			g_camera3D->Update();
		}


		void DebugShootingRangeScene::SpawnPickups()
		{
			/*
			 * 物資は配置表から撒く。場所も中身も毎回抽選されるので、
			 * ニューゲームのたびに配置と落ちている銃の種類が変わる。
			 *
			 * ヴァルプルギスの専用配置は本編の最高難易度で行う。射撃場ではF2で試射する。
			 *
			 * 決め打ちで並べたいときは、表の chance を1.0・radius を0にして
			 * 1行に1つずつ名前を書けばよい(リビルドは要らない)。
			 */
			stPickupSpawner_.Spawn(sPickupSpawnFilePath_);
		}


		void DebugShootingRangeScene::SpawnTargetEnemies()
		{
			/* 先にプールを用意する(敵はプール側でまとめて作る)。*/
			stEnemyPool_.Init();

			/* 配置表を読む。読めなければ敵は置かない(失敗はウィンドウで知らせる)。*/
			std::vector<nsDirector::EnemySpawnSetting> vecSettings;
			if (!nsK2EngineLow::nsSystem::nsTSVFile::TSVTableLoader::LoadList(sEnemySpawnFilePath_, vecSettings))
				return;

			/* 1行につき1つスポナーを置く。*/
			for (const nsDirector::EnemySpawnSetting& setting : vecSettings)
			{
				nsDirector::EnemySpawner* pSpawner = NewGO<nsDirector::EnemySpawner>(0, "enemySpawner");
				pSpawner->SetPool(&stEnemyPool_);
				pSpawner->SetSetting(setting);
				vecSpawners_.push_back(pSpawner);
			}
		}
	}
}
