#include "stdafx.h"
#include "IEnemy.h"
#include "Src/Actor/Character/Common/CharacterMovement.h"

namespace
{
	constexpr float DEATH_KNOCKBACK_DURATION = 0.20f; //! 撃破時に減速しながら吹き飛ぶ時間（秒）。
}

namespace nsApp
{
	namespace nsActor
	{
		void IEnemy::StartDeathKnockback(const Vector3& shotDirection, float distance)
		{
			hitStop_ = 0.0f;
			Vector3 direction{ shotDirection.x, 0.0f, shotDirection.z }; // 吹き飛び方向に使う弾道の水平成分。
			if (distance <= 0.0f || direction.Length() <= 0.0001f)
				return;

			direction.Normalize();
			deathKnockbackOffset_ = direction * distance;
			deathKnockbackRemaining_ = DEATH_KNOCKBACK_DURATION;
		}

		float IEnemy::LimitLifeSteal(float amount, float cap, double now, float window)
		{
			if (now >= lifeStealWindowEnd_)
			{
				lifeStealWindowEnd_ = now + window;
				lifeStealUsed_ = 0.0f;
			}
			const float allowed = std::clamp(cap - lifeStealUsed_, 0.0f, amount); // 現在の制限期間で吸収できるHP量。
			lifeStealUsed_ += allowed;
			return allowed;
		}

		Quaternion IEnemy::GetDeathKnockbackTilt() const
		{
			Vector3 axis{ deathKnockbackOffset_.z, 0.0f, -deathKnockbackOffset_.x }; // 吹き飛び方向にモデルを倒す回転軸。
			axis.Normalize();
			const float remaining = deathKnockbackRemaining_ / DEATH_KNOCKBACK_DURATION; // 吹き飛び時間の残り割合。
			Quaternion tilt; // モデルに加える死亡時の傾き。
			tilt.SetRotation(axis, DirectX::XMConvertToRadians(78.0f) * (1.0f - remaining * remaining));
			return tilt;
		}

		void IEnemy::UpdateDeathKnockback(CharacterMovement& movement, Vector3& position, float dt)
		{
			const float step = (std::min)(dt, deathKnockbackRemaining_); // このフレームの吹き飛び移動に使う時間。
			if (step <= 0.0f)
				return;

			/* 減速中の平均速度で、フレーム間隔によらず同じ距離まで移動する。*/
			const float remaining = deathKnockbackRemaining_ - step; // 移動後に残る吹き飛び時間。
			const float durationSquared = DEATH_KNOCKBACK_DURATION * DEATH_KNOCKBACK_DURATION; // 減速の総移動量を正規化する分母。
			const float speedScale = (deathKnockbackRemaining_ + remaining) / durationSquared; // このフレームの平均速度への換算係数。
			position = movement.Execute(deathKnockbackOffset_ * speedScale, step);
			deathKnockbackRemaining_ = remaining;
		}

		bool IEnemy::IsHitStopped(float dt)
		{
			if (hitStop_ <= 0.0f)
				return false;
			hitStop_ -= dt;
			return true;
		}

		void IEnemy::ResetCombatState()
		{
			lifeStealWindowEnd_ = 0.0;
			lifeStealUsed_ = 0.0f;
			hitStop_ = 0.0f;
			deathKnockbackOffset_ = Vector3::Zero;
			deathKnockbackRemaining_ = 0.0f;
		}
	}
}
