#include "stdafx.h"
#include "Player.h"
#include "LocalPlayerController.h"
#include "Weapon.h"
#include "Tracer.h"
#include "Src/Actor/Character/Enemy/IEnemy.h"
#include "Src/Event/EventBus.h"
#include "Src/System/GamePause.h"
#include "Src/Item/PipeBomb.h"
#include "Src/Item/Pickup.h"
#include "Src/Data/PlayerStatusTable.h"
#include "Src/Data/WeaponStatusTable.h"
#include "Src/Combat/HitBoxSet.h"
#include "Src/System/ModelBounds.h"
#include <algorithm>

#include "Src/Actor/Character/Common/CharacterAnimation.h"
#include "Src/Actor/Character/Player/State/PlayerAttackState.h"
#include "Src/Actor/Character/Player/State/PlayerIdleState.h"
#include "Src/UI/Pause/PauseUI.h"
#include "Src/Debug/MenuSmokeTest.h"
#include "GraphicsSetting.h"



namespace
{
	constexpr float MUZZLE_FORWARD = 50.0f;					//! 銃口の前方オフセット(照準方向)。
	constexpr float MUZZLE_RIGHT = 40.0f;					//! トレーサー始点を目線から右へずらす量(線を斜めに見せる)。
	constexpr float MUZZLE_DOWN = -32.0f;					//! トレーサー始点を目線から下へずらす量(負で下)。
	constexpr float ENEMY_CENTER_HEIGHT_FOR_SHOVE = 85.0f;	//! 突き飛ばしの手応えを出す高さ(敵の体の中心)。
	constexpr int SHOVE_DAMAGE = 10;						//! 突き飛ばしで与えるダメージ。押し返しが主で、削るのはおまけ。
	constexpr float CAPSULE_RADIUS = 25.0f;					//! 移動用カプセルの半径(壁との押し戻しに使う)。
	constexpr float CAPSULE_HEIGHT = 120.0f;				//! 移動用カプセルの高さ。
	constexpr float HEAL_EFFECT_HEIGHT = 80.0f;				//! 回復の演出を出す高さ(胸のあたり)。

	/*
	 * 二丁持ちになった瞬間の演出の時間割り(秒。演出が始まってからの時間)。
	 *   0                〜 DUAL_GLOW_FULL      : 今の銃が光に包まれていく
	 *   DUAL_FLASH_START 〜 DUAL_FLASH_FULL     : 画面が紫がかった黒に沈んでいく(沈みきった所で左手の銃を出す)
	 *   DUAL_FLASH_FULL  〜 DUAL_FLASH_HOLD_END : 沈んだまま
	 *   DUAL_FLASH_HOLD_END 〜 DUAL_END         : 画面が戻り、銃の光も引いて、二丁拳銃が見えてくる
	 */
	constexpr float DUAL_GLOW_FULL = 0.35f;			//! 銃が光に包まれきる時刻。
	constexpr float DUAL_FLASH_START = 0.25f;		//! 画面が沈み始める時刻。
	constexpr float DUAL_FLASH_FULL = 0.42f;		//! 画面が沈みきる時刻。ここで左手の銃を出す(闇の中で二丁に変わる)。
	constexpr float DUAL_FLASH_HOLD_END = 0.52f;	//! 画面が沈んだままでいる最後の時刻。
	constexpr float DUAL_END = 1.0f;				//! 演出が終わる時刻。

	/* 即効アイテムの名前(player.json の startQuickItem に書く文字列)。*/
	constexpr const char* QUICK_ITEM_PILLS_NAME = "Pills";				//! 鎮痛剤。
	constexpr const char* QUICK_ITEM_ADRENALINE_NAME = "Adrenaline";	//! アドレナリン。

	/**
	 * @brief 値を上限と下限の内側に収める。
	 * @param fValue 収める値。
	 * @param fLimit 上限(下限は-fLimit)。
	 * @return 収めた値。
	 */
	float ClampAbs(float fValue, float fLimit)
	{
		if (fValue > fLimit)
			return fLimit;

		if (fValue < -fLimit)
			return -fLimit;

		return fValue;
	}

	/**
	 * @brief 即効アイテムの名前を種類へ変換する。
	 * @param sName 名前("Pills" / "Adrenaline")。
	 * @return 種類。どれでもなければ None。
	 */
	nsApp::nsActor::EnQuickItem ParseQuickItem(const std::string& sName)
	{
		/* 名前が一致するものを返す。*/
		if (sName == QUICK_ITEM_PILLS_NAME)
			return nsApp::nsActor::EnQuickItem::Pills;
		if (sName == QUICK_ITEM_ADRENALINE_NAME)
			return nsApp::nsActor::EnQuickItem::Adrenaline;

		/* どれでもなければ None を返す。*/
		return nsApp::nsActor::EnQuickItem::None;
	}
}

namespace nsApp
{
	namespace nsActor
	{
		Player::~Player()
		{
			/* コントローラを破棄する。*/
			delete pController_;
			pController_ = nullptr;
		}


		bool Player::BindModels()
		{
			if (systems_.GetView().IsModelsBound())	// または view_ への薄い委譲
				return false;

			/* Start より前でも読めるよう、ステータスだけ先に取る。*/
			stPlayerStatus_ = nsData::PlayerStatusTable::Get();

			/* systems_ 経由で view_ に Bind させる。
			   今の systems_.Init を「モデルだけ」と「残り」に分けるか、
			   BindModels 内で view_.Bind(this); view_.BindModels(stPlayerStatus_, vPosition_); とする。*/
			systems_.GetView().Bind(this);	
			systems_.GetView().BindModels(stPlayerStatus_, vPosition_);
			return true;
		}


		bool Player::Start()
		{
			/* 調整用のステータスを読み込む(Assets/data/player.json。無ければ既定値)。*/
			stPlayerStatus_ = nsData::PlayerStatusTable::Get();

			/* 操作意図の供給源を作る(ローカル実機。将来ここをネット受信用に差し替えられる)。*/
			pController_ = new LocalPlayerController();

			/* 移動処理を初期化する。カプセルで壁(PhysicsStaticObject)と当たる。*/
			stMovement_.Init(CAPSULE_RADIUS, CAPSULE_HEIGHT, vPosition_);
			/*
			 * 重力は床のあるステージが入ってから有効にする。
			 * 床が無い状態で有効にすると、接地できず落ち続けてしまう。
			 */
			stMovement_.SetGravityEnabled(true);

			/* モデルとアニメーションを読み込む。*/
			systems_.Init(this, stPlayerStatus_, vPosition_);

			/* プレイ開始時の難易度を、その周回の被ダメージに反映する。 */
			const auto& health = stPlayerStatus_.stHealthRule_; // 難易度別の被ダメージ倍率を持つ体力設定。
			switch (nsData::GraphicsSetting::Get().GetDifficulty())
			{
			case nsData::Difficulty::Easy: fDifficultyDamageScale_ = health.fEasyDamageScale_; break;
			case nsData::Difficulty::Hard: fDifficultyDamageScale_ = health.fHardDamageScale_; break;
			case nsData::Difficulty::Nightmare: fDifficultyDamageScale_ = health.fNightmareDamageScale_; break;
			default: break;
			}

			/* HPと所持アイテム数をステータス表から設定する。*/
			stCharacterStatus_.stHp_.iCurrentHP_ = stPlayerStatus_.iMaxHP_;
			stCharacterStatus_.stHp_.iMaxHP_ = stPlayerStatus_.iMaxHP_;
			iMedkitCount_ = stPlayerStatus_.iMedkitCount_;
			iPipeBombCount_ = stPlayerStatus_.iPipeBombCount_;
			enQuickItem_ = ParseQuickItem(stPlayerStatus_.sStartQuickItem_);

			/* 目の高さは立ち姿から始める(ダウンすると低くなる)。*/
			fEyeHeight_ = stPlayerStatus_.fEyeHeight_;

			/* イベント発行先(勝敗管理などが購読)を取得する。デバッグシーン等、無い場合は発行しない。*/
			pEventBus_ = FindGO<nsEvent::EventBus>("eventBus");

			/* 初期所持武器を登録する。マウスホイールで順番に切り替わる。*/
			stWeaponInventory_.AddWeapon(nsWeapon::EnWeaponType::Handgun);
			stWeaponInventory_.AddWeapon(nsWeapon::EnWeaponType::AssaultRifle);

			/* ステートマシンを初期化する。*/
			stTransition_.Bind(this);
			stTransition_.BuildTree();
			pStateMachine_->ChangeState(new PlayerIdleState());
			stTransition_.SetCurrentState(EnPlayerState::Idle);
		
			return true;
		}


		void Player::Update()
		{
			/* 1フレームの経過時間(秒)。*/
			const float fDeltaTime = g_gameTime->GetFrameDeltaTime();

			/* 1.操作意図を取得する(ローカル入力 or ネット受信をコントローラが吸収する)。*/
			const bool bValpurgisEquipped = IsValpurgisEquipped(); // 入力を読む時点でヴァルプルギスを構えているか。
			const bool bAwakeningReady = bValpurgisEquipped && stValpurgis_.IsAwakeningReady(); // 構えた武器が解放可能か。
			const bool bCanAct = enLifeState_ == EnLifeState::Alive && !IsHealing() && !nsSystem::IsGamePaused(); // 解放入力を受け付ける状態か。
			if (bAwakeningReady && bCanAct)
			{
				nsInput::InputMapper::GetInputManager().ConsumePadChord(nsInput::EnAction::Awakening);
			}
			pController_->PollIntent(stIntent_, !bValpurgisEquipped, !stValpurgis_.IsSliding() && !stValpurgis_.SlidThisFrame());
			if (nsDebug::IsInGameSmokeFireHeld())
			{
				stIntent_.bFirePress_ = true;
				stIntent_.bFireTrigger_ = true;
			}
			/* ポーズ処理。*/
			if (stIntent_.bPauseTrigger_)
			{
				nsUI::PauseUI* pPauseUI = FindGO<nsUI::PauseUI>("pauseUI");
				if (pPauseUI != nullptr && pPauseUI->IsBlockingPauseToggle()){
					/* オプション中は何もしない。*/
				}
				else if (!nsSystem::IsGamePaused())
					nsSystem::SetGamePaused(true);
			}


			/* ポーズ中は更新を止める(モデル位置だけ維持)。*/
			if (nsSystem::IsGamePaused())
			{
				/* ポーズ中は描画だけする。*/
				systems_.Present();
				return;
			}

			if (enLifeState_ == EnLifeState::Alive)
				UpdateValpurgisDebug();
			if (fDualTransformTime_ >= 0.0f)
			{
				fDualTransformTime_ += fDeltaTime;
				if (fDualTransformTime_ > DUAL_END)
					fDualTransformTime_ = -1.0f;
			}

			if (IsValpurgisEquipped())
				fAdsRate_ = 0.0f;

			/* 2.視点を回す。倒れていても首は回せる(ダウン中にピストルで狙うため)。*/
			systems_.GetUpdate().UpdateLook(stIntent_);

			/* 3.覗き込みと拡散、反動、体力の時間経過、目の高さを進める。*/
			systems_.GetUpdate().UpdateStanceSpread(fDeltaTime);
			systems_.GetUpdate().UpdateRecoil(fDeltaTime);
			systems_.GetUpdate().UpdateHealth(fDeltaTime);
			systems_.GetUpdate().UpdateEyeHeight(fDeltaTime);	

			/* 4.生命状態を更新する(ダウン中は出血が進み、尽きると死亡)。*/
			systems_.GetUpdate().UpdateLifeState(fDeltaTime);

			/* 5.生命状態ごとにできることが違う。*/
			switch (enLifeState_)
			{
			case EnLifeState::Alive:
				/* 生きているので、移動・射撃・アイテム使用などができる。*/
				stValpurgis_.Update(*this, fDeltaTime);
				systems_.GetUpdate().UpdateMove(fDeltaTime, stIntent_);
				systems_.GetUpdate().UpdateViewSway(fDeltaTime, stIntent_);

				/* 移動の結果から揺れを作る。射撃の起点(目の位置)にも効くので武器より先に更新する。*/
				PlayerAttackState::TickWeapon(this, fDeltaTime);
				UpdateItems(fDeltaTime);
				systems_.GetItem().UpdateValpurgisPickup(fDeltaTime);
				UpdateAction();
				/* フレームの途中の持ち替え・取得にも、ADSと専用の行動状態を合わせる。*/
				if (IsValpurgisEquipped())
					fAdsRate_ = 0.0f;
				else
					stValpurgis_.CancelActions();
				break;

			case EnLifeState::Down:
				/* 倒れているので動けないが、本家と同じくサブ武器(ピストル)でなら撃てる。*/
				bIsMoving_ = false;
				bIsSprinting_ = false;
				bIsCrouching_ = false;
				systems_.GetUpdate().UpdateViewSway(fDeltaTime, stIntent_);
				PlayerAttackState::TickWeapon(this, fDeltaTime);
				break;

			case EnLifeState::Dead:
				/* 何もできない。武器のクールダウン等だけ進め、揺れは収まっていく。*/
				bIsMoving_ = false;
				bIsSprinting_ = false;
				bIsCrouching_ = false;
				stWeaponInventory_.Update(fDeltaTime);
				systems_.GetUpdate().UpdateViewSway(fDeltaTime, stIntent_);
				break;
			}

			/* ICharacter(Actor)の共通更新処理(ステートマシン更新等)。*/
			ICharacter::Update();
			systems_.Present();
		}


		void Player::Render(RenderContext& rc)
		{
			if (nsSystem::IsCinematicActive())
				return;

			/* モデルを描画する。*/
			systems_.Render(rc);
		}


		Vector3 Player::GetLookDirection() const
		{
			/* 操作した向きに射撃の反動を足したものが実際の視線になる。*/
			const float fYaw = fCameraYaw_ + fRecoilYaw_;
			const float fPitch = fCameraPitch_ + fRecoilPitch_;

			/* ヨー(水平)＋ピッチ(上下)から視線の単位ベクトルを作る。カメラと照準で共通。*/
			const float fCosPitch = cosf(fPitch);
			return Vector3(fCosPitch * sinf(fYaw), sinf(fPitch), fCosPitch * cosf(fYaw));
		}


		float Player::GetDualGlowRate() const
		{
			const float t = fDualTransformTime_;
			if (t < 0.0f)
				return 0.0f;

			/* 光に包まれていく → 画面が沈んでいる間はそのまま → 画面が戻るのと一緒に消える。*/
			if (t < DUAL_GLOW_FULL)
				return t / DUAL_GLOW_FULL;
			if (t < DUAL_FLASH_HOLD_END)
				return 1.0f;
			return (std::max)(0.0f, 1.0f - (t - DUAL_FLASH_HOLD_END) / (DUAL_END - DUAL_FLASH_HOLD_END));
		}


		float Player::GetDualFlashRate() const
		{
			const float t = fDualTransformTime_;
			if (t < DUAL_FLASH_START)
				return 0.0f;

			/* 沈んでいく → 沈んだまま → 戻っていく。*/
			if (t < DUAL_FLASH_FULL)
				return (t - DUAL_FLASH_START) / (DUAL_FLASH_FULL - DUAL_FLASH_START);
			if (t < DUAL_FLASH_HOLD_END)
				return 1.0f;
			return (std::max)(0.0f, 1.0f - (t - DUAL_FLASH_HOLD_END) / (DUAL_END - DUAL_FLASH_HOLD_END));
		}


		bool Player::IsDualSwapHidden() const
		{
			/* 画面が沈みきるまでは、左手の銃を出さない。*/
			return fDualTransformTime_ >= 0.0f && fDualTransformTime_ < DUAL_FLASH_FULL;
		}


		float Player::GetAdsZoomRate()
		{
			/* 武器が無ければ画角を変えない。*/
			nsWeapon::Weapon* pWeapon = stWeaponInventory_.GetCurrentWeapon();
			if (pWeapon == nullptr)
				return 1.0f;

			return pWeapon->GetAdsZoomRate();
		}


		void Player::DealBulletDamage(IEnemy* pEnemy, int iDamage, const Vector3& vHitPoint, const Vector3& vShotDir, bool bHeadShot)
		{
			if (pEnemy == nullptr)
				return;

			
			if (iDamage < 1)
				iDamage = 1;

			const bool bValpurgis = enLifeState_ == EnLifeState::Alive && IsValpurgisEquipped(); // 命中にヴァルプルギスの固有効果を適用するか。
			if (bValpurgis)
				iDamage = stValpurgis_.ApplyDamageBonus(*pEnemy, GetEyePosition(), iDamage);

			const int iHpBefore = pEnemy->GetCurrentHP(); // ダメージを受ける前の敵のHP。
			pEnemy->ApplyDamage(iDamage);
			const int iDealt = iHpBefore - pEnemy->GetCurrentHP(); // 吸収の計算に使う実際に減ったHP。
			const bool bKilled = iHpBefore > 0 && pEnemy->IsDead(); // 今回の命中で初めて敵を倒したか。
			if (bValpurgis && iDealt > 0)
			{
				stValpurgis_.OnHit(*this, *pEnemy, iDealt);
				if (bKilled)
					stValpurgis_.OnKill(*this, *pEnemy, vHitPoint, vShotDir);
				else
					pEnemy->StartHitStop(stValpurgis_.GetHitStopDuration());
			}
			PublishGameEvent(nsEvent::EnGameEvent::BulletHit, vHitPoint, vShotDir, iDamage, bHeadShot);

			if (!nsData::GraphicsSetting::Get().GetVideo().IsON(nsData::VideoItem::BloodEffect))
				pEnemy->NotifyHitFlash();

			if (!bKilled)
				return;

			Vector3 vKillPos = pEnemy->GetPosition();
			vKillPos.y += nsCombat::HitBoxSet::GetShared(CharacterModelType::Common).GetHeight() * 0.5f;
			PublishGameEvent(nsEvent::EnGameEvent::EnemyKilled, vKillPos);
		}


		void Player::EnterDown()
		{
			stValpurgis_.CancelActions(true);
			/*
			 * 恒久HPは1に留める。0にすると敵が「倒した」と見なして攻撃をやめてしまい、
			 * 倒れているところを殴られ続ける本家の緊張感が出ないため。
			 */
			stCharacterStatus_.stHp_.iCurrentHP_ = 1;
			fTempHP_ = 0.0f;

			enLifeState_ = EnLifeState::Down;
			fBleedOutTimer_ = stPlayerStatus_.fBleedOutTime_;

			/* 途中だった回復は無かったことになる。*/
			bIsHealing_ = false;
			fMedkitProgress_ = 0.0f;
			bIsMoving_ = false;
			bIsSprinting_ = false;

			/* 倒れているあいだはサブ武器(ピストル)しか撃てない。*/
			stWeaponInventory_.SwitchToSlot(nsWeapon::EnWeaponSlot::Sub);

			PublishGameEvent(nsEvent::EnGameEvent::PlayerDowned);
		}


		void Player::EnterDead()
		{
			stValpurgis_.CancelActions(true);
			stCharacterStatus_.stHp_.iCurrentHP_ = 0;
			fTempHP_ = 0.0f;
			fBleedOutTimer_ = 0.0f;
			bIsHealing_ = false;
			fMedkitProgress_ = 0.0f;
			enLifeState_ = EnLifeState::Dead;

			PublishGameEvent(nsEvent::EnGameEvent::PlayerDead);
		}


		void Player::Revive()
		{
			/* ダウン中のみ救助可能(将来の味方/BOTが呼ぶ想定)。*/
			if (enLifeState_ != EnLifeState::Down)
				return;

			/*
			 * 本家と同じく、恒久HPはわずかに戻るだけで、残りは時間で減る一時体力で補う。
			 * メディキットを使わずに復帰した回数を数え、上限に達すると白黒(次のダウンで死亡)になる。
			 */
			stCharacterStatus_.stHp_.iCurrentHP_ = stPlayerStatus_.iReviveHP_;
			fTempHP_ = 0.0f;
			AddTempHP(stPlayerStatus_.stHealthRule_.iReviveTempHP_);
			iReviveCount_++;

			enLifeState_ = EnLifeState::Alive;
			fBleedOutTimer_ = 0.0f;
			PublishGameEvent(nsEvent::EnGameEvent::PlayerRevived);
		}


		void Player::DebugRestockItems()
		{
			iMedkitCount_++;
			iPipeBombCount_++;

			/* 即効アイテムは1つしか持てないので、空いていれば鎮痛剤を入れる。*/
			if (enQuickItem_ == EnQuickItem::None)
				enQuickItem_ = EnQuickItem::Pills;
		}


		void Player::ApplyDamage(int iDamage)
		{
			ApplyDamageInternal(iDamage, true);
		}


		void Player::ApplyHazardDamage(int iDamage)
		{
			ApplyDamageInternal(iDamage, false);
		}


		void Player::ApplyDamageInternal(int iDamage, bool bCanJustDodge)
		{
			/* 死んでいれば何も起きない。0以下のダメージも無視する。*/
			if (enLifeState_ == EnLifeState::Dead || iDamage <= 0)
				return;

			if (bCanJustDodge && enLifeState_ == EnLifeState::Alive && stValpurgis_.TryDodge(*this))
				return;

			const float damageScale = std::isfinite(fDifficultyDamageScale_) ? std::clamp(fDifficultyDamageScale_, 0.01f, 10.0f) : 1.0f; // 設定値を有効範囲へ収めた被ダメージ倍率。
			iDamage = (std::max)(1, static_cast<int>(std::lround(iDamage * damageScale)));

			/* 攻撃を受けたことを通知する(画面の赤い幕など)。一時体力で受け止めた場合も痛みは伝える。*/
			PublishGameEvent(nsEvent::EnGameEvent::PlayerDamaged, vPosition_, Vector3::Zero, iDamage);

			/* 回復の途中で殴られると手が止まり、やり直しになる。*/
			bIsHealing_ = false;
			fMedkitProgress_ = 0.0f;

			/* ダウン中は体力ではなく出血時間が削られる。尽きたときの死亡は UpdateLifeState が拾う。*/
			if (enLifeState_ == EnLifeState::Down)
			{
				fBleedOutTimer_ -= static_cast<float>(iDamage) * stPlayerStatus_.stHealthRule_.fDownDamageTimeRate_;
				return;
			}

			/* 一時体力から先に削る。*/
			float fRemain = static_cast<float>(iDamage);
			if (fTempHP_ > 0.0f)
			{
				const float fAbsorb = (fTempHP_ < fRemain) ? fTempHP_ : fRemain;
				fTempHP_ -= fAbsorb;
				fRemain -= fAbsorb;
			}

			/* 残りを恒久HPから引く。端数は切り上げて、受け止め切れなかったぶんは必ず届くようにする。*/
			const int iPermanentDamage = static_cast<int>(ceilf(fRemain));
			if (iPermanentDamage <= 0)
				return;

			ICharacter::ApplyDamage(iPermanentDamage);

			/* 恒久HPが尽きたらダウン。白黒なら救助の余地が無いのでそのまま死亡する。*/
			if (IsDead())
			{
				if (IsBlackAndWhite())
					EnterDead();
				else
					EnterDown();
			}
		}


		void Player::AddTempHP(int iAmount)
		{
			fTempHP_ += static_cast<float>(iAmount);

			/* 合計が最大HPを超えないよう切り詰める。*/
			const float fMaxTemp = static_cast<float>(GetMaxHP() - GetCurrentHP());
			if (fTempHP_ > fMaxTemp)
				fTempHP_ = fMaxTemp;

			if (fTempHP_ < 0.0f)
				fTempHP_ = 0.0f;
		}


		float Player::GetMoveSpeedRate() const
		{
			const nsData::HealthRuleStatus& stRule = stPlayerStatus_.stHealthRule_;

			if (IsValpurgisEquipped())
				return stValpurgis_.GetMoveSpeedScale() * (IsAdrenalineActive() ? stRule.fAdrenalineSpeedRate_ : 1.0f);

			/* アドレナリンが効いていれば痛みを忘れて速く動ける。*/
			if (IsAdrenalineActive())
				return stRule.fAdrenalineSpeedRate_;

			/* 合計HPが少ないほど足が遅くなる(瀕死→負傷歩行→通常)。*/
			const int iTotalHP = GetTotalHP();
			if (iTotalHP <= stRule.iCriticalHP_)
				return stRule.fCriticalSpeedRate_;

			if (iTotalHP < stRule.iLimpHP_)
				return stRule.fLimpSpeedRate_;

			return 1.0f;
		}


		bool Player::IsDodgingAttackInRange(const Vector3& origin, float radius) const
		{
			return IsValpurgisEquipped() && stValpurgis_.WasInDodgeRange(origin, radius);
		}

		bool Player::IsLimping() const
		{
			return !IsValpurgisEquipped() && !IsAdrenalineActive() && (GetTotalHP() < stPlayerStatus_.stHealthRule_.iLimpHP_);
		}

		void Player::FindHitEnemies(const Vector3& vRayStart, const Vector3& vRayDirection, int iMaxCount, std::vector<HitEnemy>& vecOutHits)
		{
			systems_.GetCalc().FindHitEnemies(vRayStart, vRayDirection, GetPlayerStatus().fWeaponRange_, iMaxCount, vecOutHits);
		}

		bool Player::IsValpurgisEquipped() const
		{
			const nsWeapon::Weapon* weapon = stWeaponInventory_.GetWeapon(stWeaponInventory_.GetCurrentSlot()); // 現在構えている武器。
			return weapon != nullptr && weapon->GetType() == nsWeapon::EnWeaponType::DualHandgun;
		}


		void Player::UpdateValpurgisDebug()
		{
			const auto& mapper = nsInput::InputMapper::GetInputManager(); // 調整とデバッグ付与の操作を取得する入力管理。
#ifdef ENABLE_DEBUG_COMMANDS
			if (mapper.IsActionActive(nsInput::EnAction::DebugReloadValpurgis))
				DebugPrintW(L"[Valpurgis] JSON: %ls\n", Valpurgis::ReloadSettings() ? L"reloaded" : L"load failed");

			if (mapper.IsActionActive(nsInput::EnAction::DebugToggleMiasma))
				stValpurgis_.ToggleMiasma();
#endif

			if (!mapper.IsActionActive(nsInput::EnAction::DebugGiveValpurgis))
				return;

			GiveValpurgis(true);
		}


		void Player::GiveValpurgis(bool bDebug)
		{
			const nsWeapon::Weapon* main = stWeaponInventory_.GetWeapon(nsWeapon::EnWeaponSlot::Main); // 付与前に確認するメイン武器。
			if (main != nullptr && main->GetType() == nsWeapon::EnWeaponType::DualHandgun)
				return;

			auto* pickup = NewGO<nsItem::Pickup>(0, "pickup"); // 通常の拾得処理を経由して武器を付与するための拾得物。
			pickup->SetupWeapon(nsWeapon::EnWeaponType::DualHandgun, vPosition_);
			systems_.GetItem().SwapWeaponWithPickup(pickup, bDebug);
			DeleteGO(pickup);
		}


		void Player::NotifyValpurgisAcquired()
		{
			if (!stValpurgis_.Acquire())
				return;

			fAdsRate_ = 0.0f;
			fDualTransformTime_ = 0.0f;
			PublishGameEvent(nsEvent::EnGameEvent::WeaponDualWielded, GetEyePosition());
		}


		bool Player::IsModelsBound() const
		{
			/* systems_ 経由で view_ に委譲する。*/
			return systems_.GetView().IsModelsBound();
		}


		void Player::PublishGameEvent(nsEvent::EnGameEvent enType, const Vector3& vPosition, const Vector3& vDirection, int iParam, bool bIsCritical)
		{
			/* イベントバスが無ければ取得する。デバッグシーン等、無い場合は発行しない。*/
			if (pEventBus_ == nullptr)
				pEventBus_ = FindGO<nsEvent::EventBus>("eventBus");

			/* バスが取得できていれば発行する。*/
			if (pEventBus_ == nullptr)
				return;

			nsEvent::GameEvent stEvent;
			stEvent.enType_ = enType;
			stEvent.vPosition_ = vPosition;
			stEvent.vDirection_ = vDirection;
			stEvent.iParam_ = iParam;
			stEvent.bIsCritical_ = bIsCritical;
			pEventBus_->Publish(stEvent);
		}
	}
}
