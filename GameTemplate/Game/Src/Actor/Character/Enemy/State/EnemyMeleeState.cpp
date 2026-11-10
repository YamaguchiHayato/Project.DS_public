#include "stdafx.h"
#include "EnemyMeleeState.h"

namespace nsApp
{
	namespace nsActor
	{
		EnEnemyState EnemyMeleeState::GetStateKind() const
		{
			/* 樹の節は Melee。*/
			return EnEnemyState::Melee;
		}


		void EnemyMeleeState::OnEnter()
		{
			/* 近接に入ったらすぐ殴れるようにする。*/
			pEnemy_->ReadyAttack();

			/* 近接アニメを再生する。*/
			pEnemy_->PlayMelee();
		}


		void EnemyMeleeState::OnUpdate()
		{
			/* 近接攻撃する。*/
			pEnemy_->AttackMelee();
		}
	}
}