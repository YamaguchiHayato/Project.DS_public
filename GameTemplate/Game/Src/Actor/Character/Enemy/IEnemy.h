#pragma once
#include "Src/Actor/Character/ICharacter.h"
#include "Src/Actor/Character/Common/CharacterMovement.h"
#include "Src/Actor/Character/Enemy/Transition/EnEnemyState.h"
#include "Src/StateMachine/StateMachine.h"
#include <algorithm>

namespace nsApp
{
	namespace nsActor
	{
		/**
		 * @file   IEnemy.h
		 * @brief  敵が State / Transition に見せる共通の口。
		 * @details 具体種の差はここに出さない。
		 * @author Yamaguchi Hayato
		 * @date   2026/08/26
		 */
		class IEnemy : public ICharacter
		{
		public:
			/* デストラクタ。*/
			virtual ~IEnemy() = default;

			/**
			 * @brief 遷移樹に判定を依頼する。
			 * @return 切り替えたら true。
			 */
			virtual bool TryChangeState() = 0;

			/**
			 * @brief 現在のステート種別を遷移樹へ通知する。
			 * @param enState 入ったステート種別。
			 */
			virtual void NotifyEnemyState(EnEnemyState enState) = 0;

			/**
			 * @brief ステートマシーンを取得する。
			 * @return ステートマシーン（非所有）。
			 */
			virtual nsState::StateMachine<Actor>* GetStateMachine() = 0;

			/**
			 * @brief 対象が死亡しているか。
			 * @return 死亡していれば true。
			 */
			virtual bool IsTargetDead() const = 0;

			/**
			 * @brief アグロ円内か。
			 * @return 円内なら true。
			 */
			virtual bool IsTargetInAggroRange() = 0;

			/**
			 * @brief 攻撃範囲内か。
			 * @return 範囲内なら true。
			 */
			virtual bool IsTargetInAttackRange() = 0;

			/**
			 * @brief 視線が通っているか。
			 * @return 通っていれば true。
			 */
			virtual bool IsTargetVisible() const = 0;

			/**
			 * @brief 待機アニメを再生する。
			 */
			virtual void PlayIdle() = 0;

			/**
			 * @brief 歩きアニメを再生する。
			 */
			virtual void PlayWalk() = 0;

			/**
			 * @brief  徘徊を開始する。
			 */
			virtual void BeginWander() = 0;

			/**
			 * @brief 徘徊を1フレーム進める。
			 */
			virtual void ExecuteWander() = 0;

			/**
			 * @brief 徘徊が終了したか。
			 * @return 終わっていれば true。
			 */
			virtual bool IsWanderDone() const = 0;	

			/**
			 * @brief 待機時間が終わったか。
			 * @return 終わっていれば true。
			 */
			virtual bool IsIdleDone() const = 0 ;

			/**
			 * @brief 待機タイマーをリセットする。
			 */
			virtual void ResetIdleTimer() = 0;
			
			/**
			 * @brief 走りアニメを再生する。
			 */
			virtual void PlayRun() = 0;

			/**
			 * @brief 攻撃アニメを再生する。
			 */
			virtual void PlayAttack() = 0;

			/**
			 * @brief 近接攻撃アニメを再生する。
			 */
			virtual void PlayMelee() = 0;
			
			/**
			 * @brief 近接攻撃を実行する。
			 */
			virtual void AttackMelee() = 0;

			/**
			 * @brief 対象が近接攻撃範囲内か。
			 * @return 範囲内なら true。
			 */
			virtual bool IsTargetInMeleeRange() = 0;

			/**
			 * @brief 死亡演出を再生する。
			 */
			virtual void PlayDeath() = 0;

			/**
			 * @brief 対象へ移動する。
			 */
			virtual void MoveToTarget() = 0;

			/**
			 * @brief すぐ攻撃できる状態にする。
			 */
			virtual void ReadyAttack() = 0;

			/**
			 * @brief 対象を攻撃する。
			 */
			virtual void AttackTarget() = 0;

			/**
			 * @brief ノックバック開始待ちか。
			 * @return 待ちなら true。
			 */
			virtual bool IsKnockBackPending() const = 0;

			/**
			 * @brief ノックバックが終了したか。
			 * @return 終了していれば true。
			 */
			virtual bool IsKnockBackFinished() const = 0;

			/**
			 * @brief ノックバック開始時の準備をする。
			 */
			virtual void BeginKnockBack() = 0;

			/**
			 * @brief ノックバック移動を1フレーム進める。
			 */
			virtual void ExecuteKnockBack() = 0;

			/**
			 * @brief 死亡演出を進める。
			 */
			virtual void ExecuteDeth() = 0;

			/**
			 * @brief 死亡演出が終わったか。
			 * @return 終わっていれば true。
			 */
			virtual bool IsDeathFadeDone() const = 0;


		/* ObjectPool系の関数。*/
		public:
			/**
			 * @brief 敵を有効にする。
			 * @param vPos 位置。
			 * @param pTarget 対象。
			 */
			virtual void Activate(const Vector3& vPos, ICharacter* pTarget) = 0;

			/**
			 * @brief プール待機へ戻す。
			 * @details 倒した敵をプールへ還元する。
			 */
			virtual void Deactivate() = 0;

			/**
			 * @brief プール待機中か。
			 * @return 待機中なら true。
			 */
			virtual bool IsPoolInactive() const = 0;

			/**
			 * @brief 流血OFF時の被弾赤点滅を始める。
			 */
			virtual void NotifyHitFlash() = 0;

			/**
			 * @brief 被弾赤点滅を1フレーム進める。
			 * @param deltaTime 経過秒。
			 */
			virtual void UpdateHitFlash(float deltaTime) = 0;

			/**
			 * @brief 現在位置を設定する(突き飛ばしなど外部から動かす場合に使う)。
			 * @param vPosition 設定する位置。
			 */
			virtual void SetPosition(const Vector3& vPosition) = 0;
			virtual Vector3 GetFacingDirection() const = 0;
			virtual bool IsSpecialEnemy() const { return false; }

			void StartHitStop(float duration) { hitStop_ = (std::max)(hitStop_, duration); }

			void StartDeathKnockback(const Vector3& shotDirection, float distance)
			{
				hitStop_ = 0.0f;
				Vector3 direction{ shotDirection.x, 0.0f, shotDirection.z };
				if (distance <= 0.0f || direction.Length() <= 0.0001f)
					return;

				direction.Normalize();
				deathKnockbackOffset_ = direction * distance;
				deathKnockbackRemaining_ = DEATH_KNOCKBACK_DURATION;
			}

			//! この個体から一定時間内に吸収できるHPを制限する。
			float LimitLifeSteal(float amount, float cap, double now, float window)
			{
				if (now >= lifeStealWindowEnd_)
				{
					lifeStealWindowEnd_ = now + window;
					lifeStealUsed_ = 0.0f;
				}
				const float allowed = std::clamp(cap - lifeStealUsed_, 0.0f, amount);
				lifeStealUsed_ += allowed;
				return allowed;
			}

		protected:
			bool HasDeathKnockback() const { return deathKnockbackOffset_.Length() > 0.0f; }

			Quaternion GetDeathKnockbackTilt() const
			{
				Vector3 axis{ deathKnockbackOffset_.z, 0.0f, -deathKnockbackOffset_.x };
				axis.Normalize();
				const float remaining = deathKnockbackRemaining_ / DEATH_KNOCKBACK_DURATION;
				Quaternion tilt;
				tilt.SetRotation(axis, DirectX::XMConvertToRadians(78.0f) * (1.0f - remaining * remaining));
				return tilt;
			}

			void UpdateDeathKnockback(CharacterMovement& movement, Vector3& position, float dt)
			{
				const float step = (std::min)(dt, deathKnockbackRemaining_);
				if (step <= 0.0f)
					return;

				/* 減速中の平均速度で、フレーム間隔によらず同じ距離まで移動する。*/
				const float remaining = deathKnockbackRemaining_ - step;
				const float speedScale = (deathKnockbackRemaining_ + remaining) /
					(DEATH_KNOCKBACK_DURATION * DEATH_KNOCKBACK_DURATION);
				position = movement.Execute(deathKnockbackOffset_ * speedScale, step);
				deathKnockbackRemaining_ = remaining;
			}

			bool IsHitStopped(float dt)
			{
				if (hitStop_ <= 0.0f)
					return false;
				hitStop_ -= dt;
				return true;
			}

			void ResetCombatState()
			{
				lifeStealWindowEnd_ = 0.0;
				lifeStealUsed_ = 0.0f;
				hitStop_ = 0.0f;
				deathKnockbackOffset_ = Vector3::Zero;
				deathKnockbackRemaining_ = 0.0f;
			}

		private:
			static constexpr float DEATH_KNOCKBACK_DURATION = 0.20f;
			float hitStop_ = 0.0f;
			Vector3 deathKnockbackOffset_ = Vector3::Zero;
			float deathKnockbackRemaining_ = 0.0f;
			double lifeStealWindowEnd_ = 0.0;
			float lifeStealUsed_ = 0.0f;
		};
	}
}
