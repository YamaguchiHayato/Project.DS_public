#include "stdafx.h"
#include "EnemyPool.h"
#include "Src/Actor/Character/Enemy/CommonEnemy.h"
#include "Src/Actor/Character/Enemy/BomberEnemy.h"
#include "Src/Actor/Character/Enemy/BiteEnemy.h"
#include "Src/Actor/Character/Enemy/BileGlob.h"
#include "Src/Actor/Character/Enemy/BilePuddle.h"

namespace
{
	/**
	 * @brief 2点のXZ距離を返す。
	 * @param vA 一方の座標。
	 * @param vB もう一方の座標。
	 * @return XZ平面上の距離。
	 */
	float DistanceXZ(const Vector3& vA, const Vector3& vB)
	{
		const float fDx = vA.x - vB.x;
		const float fDz = vA.z - vB.z;
		return sqrtf(fDx * fDx + fDz * fDz);
	}
}


namespace nsApp
{
	namespace nsDirector 
	{
		void EnemyPool::Init()
		{
			/* 一括で埋める（デバッグ用）。本編は InitStep を使う。*/
			while (!InitStep(64))
			{
			}
		}


		bool EnemyPool::InitStep(int iMaxNewThisFrame)
		{
			if (bInited_)
				return true;

			if (iMaxNewThisFrame < 1)
				iMaxNewThisFrame = 1;

			int iCreated = 0;
			for (int i = 0; i < COMMON_POOL_SIZE && iCreated < iMaxNewThisFrame; ++i)
			{
				if (pCommonPoolNum_[i] != nullptr)
					continue;
				pCommonPoolNum_[i] = NewGO<nsActor::CommonEnemy>(0, "commonEnemy");
				++iCreated;
			}
			for (int i = 0; i < BOMBER_POOL_SIZE && iCreated < iMaxNewThisFrame; ++i)
			{
				if (pBomberPoolNum_[i] != nullptr)
					continue;
				pBomberPoolNum_[i] = NewGO<nsActor::BomberEnemy>(0, "bomberEnemy");
				++iCreated;
			}
			for (int i = 0; i < BITE_POOL_SIZE && iCreated < iMaxNewThisFrame; ++i)
			{
				if (pBitePoolNum_[i] != nullptr)
					continue;
				pBitePoolNum_[i] = NewGO<nsActor::BiteEnemy>(0, "bileEnemy");
				++iCreated;
			}

			/* 全枠が埋まっていれば完了。*/
			for (int i = 0; i < COMMON_POOL_SIZE; ++i)
			{
				if (pCommonPoolNum_[i] == nullptr)
					return false;
			}
			for (int i = 0; i < BOMBER_POOL_SIZE; ++i)
			{
				if (pBomberPoolNum_[i] == nullptr)
					return false;
			}
			for (int i = 0; i < BITE_POOL_SIZE; ++i)
			{
				if (pBitePoolNum_[i] == nullptr)
					return false;
			}

			bInited_ = true;
			return true;
		}


		nsActor::IEnemy* EnemyPool::Spawn(CharacterModelType enType, const Vector3& vPosition, nsActor::ICharacter* pTarget)
		{
			/* 未初期化の場合、nullptrを返す。*/
			if (!bInited_)
				return nullptr;

			/* プールから未使用の敵キャラクターを探す。*/
			if (enType == CharacterModelType::Common)
			{
				/* プールのサイズ分、敵キャラクターを探す。*/
				for (int i = 0; i < COMMON_POOL_SIZE; ++i)
				{
					/* プールの敵キャラクターが非アクティブであれば、生成する。*/
					if (pCommonPoolNum_[i] == nullptr || !pCommonPoolNum_[i]->IsPoolInactive())
						continue;

					/* プールから出して戦場に出す。*/
					pCommonPoolNum_[i]->Activate(vPosition, pTarget);
					return pCommonPoolNum_[i];
				}

				/* プールに空きがない場合、nullptrを返す。*/
				return nullptr;
			}

			/* ボンバーゾンビの生成。*/
			if (enType == CharacterModelType::Bomber)
			{
				/* プールのサイズ分、敵キャラクターを探す。*/
				for (int i = 0; i < BOMBER_POOL_SIZE; ++i)
				{
					/* プールの敵キャラクターが非アクティブであれば、生成する。*/
					if (pBomberPoolNum_[i] == nullptr || !pBomberPoolNum_[i]->IsPoolInactive())
						continue;

					/* プールから出して戦場に出す。*/
					pBomberPoolNum_[i]->Activate(vPosition, pTarget);
					return pBomberPoolNum_[i];
				}
				return nullptr;
			}

			/* バイルゾンビの生成。*/
			if (enType == CharacterModelType::Bite)
			{
				for (int i = 0; i < BITE_POOL_SIZE; ++i)
				{
					if (pBitePoolNum_[i] == nullptr || !pBitePoolNum_[i]->IsPoolInactive())
						continue;

					pBitePoolNum_[i]->Activate(vPosition, pTarget);
					return pBitePoolNum_[i];
				}
				return nullptr;
			}

			return nullptr;
		}

		
		void EnemyPool::Release(nsActor::IEnemy* pEnemy)
		{
			/* 未初期化の場合、解放しない。*/
			if(pEnemy == nullptr)
				return;

			/* プールに戻す。*/
			if (pEnemy->IsPoolInactive())
				return;

			/* プールに戻す。*/
			pEnemy->Deactivate();
		}


		bool EnemyPool::AreAllStarted() const
		{
			/* まだ Init していなければ準備できていない。*/
			if (!bInited_)
				return false;

			/* Common プールを順に見て、Start 前の個体があれば待つ。*/
			for (int i = 0; i < COMMON_POOL_SIZE; ++i)
			{
				if (pCommonPoolNum_[i] == nullptr || !pCommonPoolNum_[i]->IsStart())
					return false;
			}

			/* Bomber プールも同様。*/
			for (int i = 0; i < BOMBER_POOL_SIZE; ++i)
			{
				if (pBomberPoolNum_[i] == nullptr || !pBomberPoolNum_[i]->IsStart())
					return false;
			}

			for (int i = 0; i < BITE_POOL_SIZE; ++i)
			{
				if (pBitePoolNum_[i] == nullptr || !pBitePoolNum_[i]->IsStart())
					return false;
			}

			return true;
		}


		int EnemyPool::CountNear(const Vector3& vCenter, float fRange) const
		{
			int iCount = 0; //! 付近の敵の数をカウントする変数。	

			/* Common: アクティブかつ範囲内だけ数える。*/
			for (int i = 0; i < COMMON_POOL_SIZE; ++i)
			{
				nsActor::CommonEnemy* pEnemy = pCommonPoolNum_[i];
				if (pEnemy == nullptr || pEnemy->IsPoolInactive())
					continue;
				if (DistanceXZ(pEnemy->GetPosition(), vCenter) > fRange)
					continue;
				++iCount;
			}

			/* Bomber: 同上。種類を分けず「付近の敵」としてまとめて数える。*/
			for (int i = 0; i < BOMBER_POOL_SIZE; ++i)
			{
				nsActor::BomberEnemy* pEnemy = pBomberPoolNum_[i];
				if (pEnemy == nullptr || pEnemy->IsPoolInactive())
					continue;
				if (DistanceXZ(pEnemy->GetPosition(), vCenter) > fRange)
					continue;
				++iCount;
			}

			/* Bite も付近上限に含める。*/
			for (int i = 0; i < BITE_POOL_SIZE; ++i)
			{
				nsActor::BiteEnemy* pEnemy = pBitePoolNum_[i];
				if (pEnemy == nullptr || pEnemy->IsPoolInactive())
					continue;
				if (DistanceXZ(pEnemy->GetPosition(), vCenter) > fRange)
					continue;
				++iCount;
			}

			return iCount;
		}


		bool EnemyPool::HasEnemyNear(const Vector3& vPos, float fClearDistance) const
		{
			/* 1体でも近ければ重なりあり。*/
			return CountNear(vPos, fClearDistance) > 0;
		}


		void EnemyPool::CollectActive(std::vector<nsActor::IEnemy*>& outEnemies) const
		{
			outEnemies.clear();
			if (!bInited_)
				return;

			for (int i = 0; i < COMMON_POOL_SIZE; ++i)
			{
				nsActor::CommonEnemy* pEnemy = pCommonPoolNum_[i];
				if (pEnemy == nullptr || pEnemy->IsPoolInactive())
					continue;
				outEnemies.push_back(pEnemy);
			}
			for (int i = 0; i < BOMBER_POOL_SIZE; ++i)
			{
				nsActor::BomberEnemy* pEnemy = pBomberPoolNum_[i];
				if (pEnemy == nullptr || pEnemy->IsPoolInactive())
					continue;
				outEnemies.push_back(pEnemy);
			}
			for (int i = 0; i < BITE_POOL_SIZE; ++i)
			{
				nsActor::BiteEnemy* pEnemy = pBitePoolNum_[i];
				if (pEnemy == nullptr || pEnemy->IsPoolInactive())
					continue;
				outEnemies.push_back(pEnemy);
			}
		}


		int EnemyPool::ActiveCount() const
		{
			int iCount = 0;

			/* Common の戦場に出ている数。*/
			for (int i = 0; i < COMMON_POOL_SIZE; ++i)
			{
				if (pCommonPoolNum_[i] == nullptr || pCommonPoolNum_[i]->IsPoolInactive())
					continue;
				++iCount;
			}

			/* Bomber も戦場に出ている分を足す。*/
			for (int i = 0; i < BOMBER_POOL_SIZE; ++i)
			{
				if (pBomberPoolNum_[i] == nullptr || pBomberPoolNum_[i]->IsPoolInactive())
					continue;
				++iCount;
			}

			/* Bite も同様。*/
			for (int i = 0; i < BITE_POOL_SIZE; ++i)
			{
				if (pBitePoolNum_[i] == nullptr || pBitePoolNum_[i]->IsPoolInactive())
					continue;
				++iCount;
			}

			return iCount;
		}


		void EnemyPool::DeleteAll()
		{
			/* プレイヤーを参照している飛翔中の毒弾と毒だまりも、敵と一緒に更新を止める。*/
			for (nsActor::BileGlob* pGlob : FindGOs<nsActor::BileGlob>("bileGlob"))
				DeleteGO(pGlob);
			for (nsActor::BilePuddle* pPuddle : FindGOs<nsActor::BilePuddle>("bilePuddle"))
				DeleteGO(pPuddle);

			/* 種類ごとに配列を回して破棄する。ポインタは消して、二重破棄を防ぐ。*/
			for (int size = 0; size < COMMON_POOL_SIZE; ++size)
			{
				DeleteGO(pCommonPoolNum_[size]);
				pCommonPoolNum_[size] = nullptr;
			}
			for (int size = 0; size < BOMBER_POOL_SIZE; ++size)
			{
				DeleteGO(pBomberPoolNum_[size]);
				pBomberPoolNum_[size] = nullptr;
			}
			for (int size = 0; size < BITE_POOL_SIZE; ++size)
			{
				DeleteGO(pBitePoolNum_[size]);
				pBitePoolNum_[size] = nullptr;
			}
		}
	}
}
