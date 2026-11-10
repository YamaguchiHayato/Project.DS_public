#pragma once

#include "Src/Actor/Character/Enemy/State/EnemyStateBase.h"

namespace nsApp
{
	namespace nsActor
	{
		/**
		 * @file   EnemyMeleeState.h
		 * @brief  敵の近接攻撃ステート。Bite が Attack.tka で殴るときに使う。
		 * @details IEnemy を所有者とする。流れは EnemyStateBase。差分は OnEnter / OnUpdate のみ。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/09: 新規作成日。
		 */
		class EnemyMeleeState : public EnemyStateBase
		{
		protected:
			/**
			 * @brief このステートの種別を返す。
			 * @return Melee。
			 */
			EnEnemyState GetStateKind() const override;

			/**
			 * @brief 近接開始時の差分処理。
			 */
			void OnEnter() override;

			/**
			 * @brief 近接更新時の差分処理。
			 */
			void OnUpdate() override;
		};
	}
}