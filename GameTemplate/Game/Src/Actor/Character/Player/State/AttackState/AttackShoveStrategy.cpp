#include "stdafx.h"
#include "AttackShoveStrategy.h"
#include "GraphicsSetting.h"
#include "Src/Actor/Character/Player/Player.h"
#include "Src/Actor/Character/Enemy/IEnemy.h"
#include "Src/Actor/Character/Enemy/CommonEnemy.h"
#include "Src/Actor/Character/Enemy/BomberEnemy.h"
#include "Src/Actor/Character/Enemy/BiteEnemy.h"
#include <vector>


namespace
{
	const float ENEMY_CENTER_HEIGHT_FOR_SHOVE = 85.0f;
	const int SHOVE_DAMAGE = 10;

	/**
	 * @brief 押せる敵を種別横断で集める。
	 * @date: 2026/11/17
	 */
	void CollectActiveEnemies(std::vector<nsApp::nsActor::IEnemy*>& out)
	{
		/* 近くの敵を探す。*/
		out.clear();
		for (auto* e : FindGOs<nsApp::nsActor::CommonEnemy>("commonEnemy"))
		{
			/* 死んでいる敵はスキップ。*/
			if (e != nullptr && !e->IsPoolInactive() && !e->IsDead())
				out.push_back(e);
		}
		for (auto* e : FindGOs<nsApp::nsActor::BomberEnemy>("bomberEnemy"))
		{
			/* 死んでいる敵はスキップ。*/
			if (e != nullptr && !e->IsPoolInactive() && !e->IsDead())
				out.push_back(e);
		}
		for (auto* e : FindGOs<nsApp::nsActor::BiteEnemy>("bileEnemy"))
		{
			/* 死んでいる敵はスキップ。*/
			if (e != nullptr && !e->IsPoolInactive() && !e->IsDead())
				out.push_back(e);
		}
	}
}


namespace nsApp
{
	namespace nsActor
	{
		void AttackShoveStrategy::Execute(Player* pPlayer, float fDeltaTime)
		{
			/* プレイヤーがいなければ何もしない。*/
			if (pPlayer == nullptr)
				return;

			/* ダウン中は近接しない（Alive のときだけ）。*/
			if (pPlayer->GetLifeState() != EnLifeState::Alive)
				return;

			/* クールダウンを進める。*/
			if (pPlayer->GetShoveCooldown() > 0.0f)
				pPlayer->AddShoveCooldown(-fDeltaTime);

			/* 押さずにいた時間で疲労が1回ぶんずつ抜けていく。*/
			pPlayer->AddShoveRestTimer(fDeltaTime);
			while (pPlayer->GetShoveFatigue() > 0 && pPlayer->GetShoveRestTimer() >= pPlayer->GetPlayerStatus().fShoveFatigueRecoverTime_)
			{
				pPlayer->AddShoveStack(-1);
				pPlayer->AddShoveRestTimer(-pPlayer->GetPlayerStatus().fShoveFatigueRecoverTime_);
			}

			/* 突き出した銃を戻す。*/
			workMotionRate_ = fDeltaTime * pPlayer->GetPlayerStatus().fShoveMotionRecoverRate_;
			if (workMotionRate_ > 1.0f)
				workMotionRate_ = 1.0f;

			/* 突き出しの疲労度を減らす。*/
			pPlayer->AddShoveMotion(-pPlayer->GetShoveMotion() * workMotionRate_);

			/* 入力が無い、またはクールダウン中なら何もしない。*/
			if (!pPlayer->GetIntent().bShoveTrigger_ || pPlayer->GetShoveCooldown() > 0.0f)
				return;

			/* メディキット使用中は押せない。*/
			if (pPlayer->IsHealing())
				return;

			/* しゃがみ中は押せない。*/
			pPlayer->AddShoveStack(1);
			pPlayer->SetShoveRestTimer(0.0f);
			workIsFatigued_ = !pPlayer->IsAdrenalineActive() && (pPlayer->GetShoveFatigue() >= pPlayer->GetPlayerStatus().iShoveFatigueCount_);
			pPlayer->SetShoveCooldown(workIsFatigued_ ? pPlayer->GetPlayerStatus().fShoveFatigueCooldownTime_ : pPlayer->GetPlayerStatus().fShoveCooldownTime_);

			/* 突き出しの疲労度を増やす。*/
			pPlayer->SetShoveMotion(1.0f);
			pPlayer->GetWeaponInventory().CancelReload();

			/* プレイヤーの向きベクトルを計算する。*/
			workAimDir_ = { sinf(pPlayer->GetCameraYaw()), 0.0f, cosf(pPlayer->GetCameraYaw()) };

			/* 近くの敵を押す。*/
			std::vector<IEnemy*> enemies;
			CollectActiveEnemies(enemies);

			/* 近くの敵を押す。*/
			for (IEnemy* pEnemy : enemies)
			{
				/* プレイヤーから敵へのベクトルと距離を計算する。*/
				workToEnemy_ = pEnemy->GetPosition() - pPlayer->GetPosition();
				workToEnemy_.y = 0.0f;
				workDist_ = workToEnemy_.Length();

				/* 押せる距離の範囲外ならスキップ。*/
				if (workDist_ <= 0.0001f || workDist_ > pPlayer->GetPlayerStatus().fShoveRange_)
					continue;

				/* プレイヤーの向きと敵へのベクトルの角度を計算する。*/
				workDir_ = workToEnemy_;
				workDir_.Normalize();

				/* プレイヤーの向きと敵へのベクトルの内積を計算する。内積が大きいほど正面にいる。*/
				if (workDir_.Dot(workAimDir_) < pPlayer->GetPlayerStatus().fShoveFrontDot_)
					continue;

				/* 敵を押す。敵の位置をプレイヤーの向きに沿って押す。*/
				pEnemy->SetPosition(pEnemy->GetPosition() + workDir_ * pPlayer->GetPlayerStatus().fShovePush_);
				pEnemy->ApplyDamage(SHOVE_DAMAGE);

				/* 敵の中心の高さに合わせてヒットエフェクトを出す。*/
				workShoveHitPos_ = pEnemy->GetPosition();
				workShoveHitPos_.y += ENEMY_CENTER_HEIGHT_FOR_SHOVE;
				pPlayer->PublishGameEvent(nsEvent::EnGameEvent::BulletHit, workShoveHitPos_, workDir_, SHOVE_DAMAGE);

				/* 流血OFFのときだけ赤点滅。*/
				const float blood = nsData::GraphicsSetting::Get().GetValue(
					nsData::SettingCategory::Video,
					static_cast<int>(nsData::VideoItem::BloodEffect));

				/* 流血OFFのときだけ赤点滅。*/
				if (blood < 0.5f)
					pEnemy->NotifyHitFlash();

				if (pEnemy->IsDead())
					pPlayer->PublishGameEvent(nsEvent::EnGameEvent::EnemyKilled, pEnemy->GetPosition());
			}

			/* デバッグ用。*/
			OutputDebugStringA("[Player] Shove!\n");
		}
	}
}