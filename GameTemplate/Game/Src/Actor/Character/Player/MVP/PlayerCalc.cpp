#include "stdafx.h"
#include "PlayerCalc.h"
#include "Src/Actor/Character/Player/Player.h"
#include "Src/Actor/Character/Enemy/IEnemy.h"
#include "Src/Actor/Character/Enemy/CommonEnemy.h"
#include "Src/Actor/Character/Enemy/BomberEnemy.h"
#include "Src/Actor/Character/Enemy/BiteEnemy.h"
#include "Src/Director/EnemyDirector.h"
#include "Src/Director/IEnemyPool.h"
#include "Src/Combat/HitBoxSet.h"
#include "Src/System/RayTest/RaycastQuery.h"
#include <algorithm>
#include "Tracer.h"
#include "Weapon.h"

namespace
{
	const float PI = 3.14159265f; //! 円周率。
	/* リロード動作の区切り。0=リロード開始、1=完了間際。*/
	const float RELOAD_PULL_END = 0.28f;			//! ここまでで銃を下げ切る(マガジンを抜く)。
	const float RELOAD_INSERT_START = 0.34f;		//! ここからマガジンを挿し込む。
	const float RELOAD_INSERT_END = 0.52f;			//! ここで挿し込み終わる。
	const float RELOAD_RAISE_START = 0.58f;			//! ここから構え直す。
	const float RELOAD_RAISE_END = 0.96f;			//! ここで構え終わる。
	const float RELOAD_SETTLE_START = 0.90f;		//! ここから戻りの行き過ぎが出る。
	const float ADS_RECOIL_RATE = 0.6f;				//! 覗き込み中の反動の倍率(構えるほど跳ねが小さくなる)。
	constexpr const char* GO_NAME_ENEMY_DIRECTOR = "enemyDirector";	//! 敵ディレクターのオブジェクト名。
	constexpr const char* GO_NAME_COMMON_ENEMY = "commonEnemy";		//! 通常ゾンビのオブジェクト名。
	constexpr const char* GO_NAME_BOMBER_ENEMY = "bomberEnemy";		//! 自爆ゾンビのオブジェクト名。
	constexpr const char* GO_NAME_BITE_ENEMY = "bileEnemy";			//! 噛みつき／酸ゾンビのオブジェクト名。

	/**
	 * @brief 指定種の稼働中ゾンビを一覧へ追加する（Director 不在時のフォールバック）。
	 * @tparam TEnemy 敵クラス。
	 * @param outEnemies 追加先の一覧。
	 * @param pObjectName 検索するゲームオブジェクト名。
	 */
	template<typename TEnemy>
	void AppendActiveEnemiesByName(std::vector<nsApp::nsActor::IEnemy*>& outEnemies, const char* pObjectName)
	{
		/* 指定名の敵を走査し、稼働中の個体だけを一覧へ積む。*/
		for (TEnemy* pEnemy : FindGOs<TEnemy>(pObjectName))
		{
			/* 無効またはプール待機中の個体は除外する。*/
			if (pEnemy == nullptr || pEnemy->IsPoolInactive())
				continue;

			outEnemies.push_back(pEnemy);
		}
	}

	/**
	 * @brief 両端がなめらかな 0〜1 の補間値を作る。
	 * @param fStart 動きが始まる位置。
	 * @param fEnd   動きが終わる位置。
	 * @param fValue いまの位置。
	 * @return 0〜1の値。範囲の外では端の値。
	 */
	float SmoothStep(float fStart, float fEnd, float fValue)
	{
		if (fEnd <= fStart)
			return (fValue < fStart) ? 0.0f : 1.0f;

		const float fRate = (fValue - fStart) / (fEnd - fStart);
		if (fRate <= 0.0f)
			return 0.0f;

		if (fRate >= 1.0f)
			return 1.0f;

		/* 3次式で両端をなめらかにする。*/
		return fRate * fRate * (3.0f - 2.0f * fRate);
	}

	/**
	 * @brief 0→1→0 と山なりに変化する値を作る(短い動きの1往復に使う)。
	 * @param fStart 動きが始まる位置。
	 * @param fEnd   動きが終わる位置。
	 * @param fValue いまの位置。
	 * @return 0〜1の値。範囲の外では0。
	 */
	float PulseCurve(float fStart, float fEnd, float fValue)
	{
		if (fValue <= fStart || fValue >= fEnd || fEnd <= fStart)
			return 0.0f;

		return sinf(PI * (fValue - fStart) / (fEnd - fStart));
	}
}


namespace nsApp
{
	namespace nsActor
	{
		void PlayerCalc::PrepareEnemyHitCache()
		{
			CollectActiveEnemies(workEnemies_);
			bEnemyCacheValid_ = true;
		}


		void PlayerCalc::ClearEnemyHitCache()
		{
			bEnemyCacheValid_ = false;
		}


		void PlayerCalc::ResetCachedDirector()
		{
			/* 破棄された Director を参照し続けないようキャッシュと作業一覧を空にする。*/
			pCachedDirector_ = nullptr;
			workEnemies_.clear();
			bEnemyCacheValid_ = false;
		}


		void PlayerCalc::CollectActiveEnemies(std::vector<IEnemy*>& outEnemies)
		{
			/* 出力先を空にしてから収集を始める。*/
			outEnemies.clear();

			/* 本編は EnemyDirector のプールから取得する（毎発 FindGOs を避ける）。*/
			if (pCachedDirector_ == nullptr || pCachedDirector_->IsDead())
				pCachedDirector_ = FindGO<nsDirector::EnemyDirector>(GO_NAME_ENEMY_DIRECTOR);

			/* プールが有効ならそのまま稼働中の敵を回収して終える。*/
			if (pCachedDirector_ != nullptr && pCachedDirector_->GetPool() != nullptr)
			{
				pCachedDirector_->GetPool()->CollectActive(outEnemies);
				return;
			}

			/* Director 不在時（射撃場など）のみ種類別に回収する。*/
			pCachedDirector_ = nullptr;
			AppendActiveEnemiesByName<CommonEnemy>(outEnemies, GO_NAME_COMMON_ENEMY);
			AppendActiveEnemiesByName<BomberEnemy>(outEnemies, GO_NAME_BOMBER_ENEMY);
			AppendActiveEnemiesByName<BiteEnemy>(outEnemies, GO_NAME_BITE_ENEMY);
		}


		float PlayerCalc::GetCurrentSpread() const
		{
			/* nullの場合、拡散無し。*/
			if (pPlayer_ == nullptr)
				return 0.0f;

			/* 武器が無ければ拡散も無い。*/
			const auto* pWeapon = pPlayer_->GetWeaponInventory().GetCurrentWeapon(); // 拡散を計算する装備中の武器。
			if (pWeapon == nullptr)
				return 0.0f;

			const float fBaseSpread = pWeapon->GetSpreadHip() + (pWeapon->GetSpreadAds() - pWeapon->GetSpreadHip()) * pPlayer_->GetAdsRate(); // 覗き込みの割合に応じた基礎拡散角。
			const float fSpread = fBaseSpread * pPlayer_->GetStanceSpreadRate() + pPlayer_->GetSpreadShot(); // 姿勢と連射を反映した拡散角。
			const bool bValpurgis = pWeapon->GetType() == nsWeapon::EnWeaponType::DualHandgun; // 固有の拡散補正を使う武器か。
			const float fScale = bValpurgis ? pPlayer_->GetValpurgis().GetFireSpreadScale() : 1.0f; // 集中射撃による拡散倍率。
			return fSpread * fScale;
		}


		Vector3 PlayerCalc::MakeSpreadDirection(const Vector3& vAimDir) const
		{
			/* 弾とクロスヘアで同じ拡散角を使う。*/
			const float fSpread = GetCurrentSpread(); // クロスヘアの表示と共通の拡散角。
			if (fSpread <= 0.0001f)
				return vAimDir;

			/* 照準を軸に、円錐の内側へランダムにずらす。*/
			workAngle_ = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX)) * 2.0f * PI;
			workRadius_ = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX)) * fSpread;

			/* 照準に垂直な2軸を作る。*/
			workRight_ = { cosf(pPlayer_->GetCameraYaw()), 0.0f, -sinf(pPlayer_->GetCameraYaw()) };
			workUp_ = vAimDir;
			workUp_.Cross(workRight_);

			/* 2軸へずらして方向を作り直す。*/
			workResult_ = vAimDir;
			workResult_ += workRight_ * (cosf(workAngle_) * workRadius_);
			workResult_ += workUp_ * (sinf(workAngle_) * workRadius_);
			workResult_.Normalize();

			return workResult_;
		}


		void PlayerCalc::CalcReloadMotion(float fReloadRate, float& fOutLower, float& fOutInsert, float& fOutSettle) const
		{
			/*
			 * 銃を下げている度合い。
			 * 前半で下げ切って(マガジンを抜く)、後半で構え直すぶんを引く。
			 */
			fOutLower = SmoothStep(0.0f, RELOAD_PULL_END, fReloadRate) - SmoothStep(RELOAD_RAISE_START, RELOAD_RAISE_END, fReloadRate);

			/* マガジンを挿し込む短い突き上げ。0→1→0 と1往復する。*/
			fOutInsert = PulseCurve(RELOAD_INSERT_START, RELOAD_INSERT_END, fReloadRate);

			/* 構え直した勢いで少し行き過ぎてから収まる。*/
			fOutSettle = PulseCurve(RELOAD_SETTLE_START, 1.0f, fReloadRate);
		}


		void PlayerCalc::ApplyFireRecoil(nsWeapon::Weapon* pWeapon)
		{
			/* nullの場合、処理しない。*/
			if (pPlayer_ == nullptr)
				return;

			/* 武器が無ければ反動も無い。*/
			if (pWeapon == nullptr)
				return;

			/* 覗き込みとスライド後の集中射撃では視点の跳ねを抑える。*/
			workAdsMul_ = 1.0f - (1.0f - ADS_RECOIL_RATE) * pPlayer_->GetAdsRate();
			const bool bValpurgis = pWeapon->GetType() == nsWeapon::EnWeaponType::DualHandgun; // 固有の反動補正を使う武器か。
			const float fRecoilScale = bValpurgis ? pPlayer_->GetValpurgis().GetFireRecoilScale() : 1.0f; // 集中射撃による反動倍率。
			const float fViewRecoil = workAdsMul_ * fRecoilScale; // 視点の跳ねに適用する反動倍率。

			/* パターンの倍率に武器の反動量を掛けて、視点を跳ね上げる。*/
			pPlayer_->AddRecoilPitch(pWeapon->GetRecoilPitch() * pWeapon->GetLastRecoilStep().fPitch_ * fViewRecoil);
			pPlayer_->AddRecoilYaw(pWeapon->GetRecoilYaw() * pWeapon->GetLastRecoilStep().fYaw_ * fViewRecoil);

			/* 銃を手前へ下げる(次のフレームから元へ戻っていく)。*/
			pPlayer_->SetWeaponKickBack(pWeapon->GetKickBack() * fRecoilScale);
		}


		void PlayerCalc::FindHitEnemies(const Vector3& vRayStart, const Vector3& vRayDirection, float fRange, int iMaxCount, std::vector<HitEnemy>& vecOutHits, bool skipDeadEnemies)
		{
			/* nullの場合、処理しない。*/
			if (pPlayer_ == nullptr)
				return;
			
			/* いまのヒット情報をクリアして、敵を集める（1発内キャッシュがあれば再利用）。*/
			vecOutHits.clear();
			if (!bEnemyCacheValid_)
				CollectActiveEnemies(workEnemies_);

			/* 敵の数だけループして、レイに触れる敵を拾う。*/
			for (IEnemy* pEnemy : workEnemies_)
			{
				/* ヴァルプルギスの連射では、倒れ切る前の敵に次の弾を吸われないようにする。 */
				if (pEnemy == nullptr || (skipDeadEnemies && pEnemy->IsDead()))
					continue;

				/* レイに触れなければスキップ。*/
				workHit_ = HitEnemy();
				const auto& hitBoxes = nsCombat::HitBoxSet::GetShared(CharacterModelType::Common); // 敵の部位判定を取得する。
				if (!hitBoxes.FindHitPart(vRayStart, vRayDirection, fRange, pEnemy->GetPosition(), workHit_.stResult_))
					continue;

				/* 命中した敵を記録する。*/
				workHit_.pEnemy_ = pEnemy;
				vecOutHits.push_back(workHit_);
			}

			/* 距離の近い順にソートして、最大数までに絞る。*/
			std::sort(vecOutHits.begin(), vecOutHits.end(), [](const HitEnemy& stA, const HitEnemy& stB) {
				return stA.stResult_.fDistance_ < stB.stResult_.fDistance_;
				});

			/* 最大数より多ければ切り捨てる。*/
			if (iMaxCount < 1)
				iMaxCount = 1;

			/* 最大数より多ければ切り捨てる。*/
			if (static_cast<int>(vecOutHits.size()) > iMaxCount)
				vecOutHits.resize(iMaxCount);
		}


		void PlayerCalc::FireHitScan(nsWeapon::Weapon* pWeapon, const Vector3& vEyePos, const Vector3& vMuzzlePos, const Vector3& vAimDir, bool bDrawTracer)
		{
			/* nullの場合、処理しない。*/
			if (pPlayer_ == nullptr || pWeapon == nullptr)
				return;

			/* 拡散のぶんだけ照準をばらつかせた、実際の弾道。*/
			workShotDir_ = MakeSpreadDirection(vAimDir);

			const bool bValpurgis = pWeapon->GetType() == nsWeapon::EnWeaponType::DualHandgun; // 固有の射撃判定を使うヴァルプルギスか。
			const auto& valpurgis = pPlayer_->GetValpurgis(); // 発射時に参照するヴァルプルギスの状態。
			const bool bAwakened = bValpurgis && valpurgis.IsAwakened(); // 解放時の貫通と弾道を適用するか。
			const int iMaxCount = bAwakened ? valpurgis.GetAwakenedMaxTargets() : pWeapon->GetPenetrateCount() + 1; // 1発で拾う敵の最大数。
			float fRange = pPlayer_->GetPlayerStatus().fWeaponRange_; // 遮蔽物で短縮する前の最大射程。
			Vector3 vRayEnd = vEyePos + workShotDir_ * fRange; // 射程、遮蔽物、敵の命中点から決まる弾道終点。
			if (bAwakened)
			{
				/* 解放中は敵を貫通するが、壁や床に届いたらそこで止まる。*/
				const auto obstacle = nsSystem::RaycastQuery().TraceStatic(vEyePos, vRayEnd); // 解放弾を止める最初の壁や床。
				if (obstacle.bHit_)
				{
					fRange = obstacle.fDistance_;
					vRayEnd = obstacle.vHitPos_;
				}
			}
			FindHitEnemies(vEyePos, workShotDir_, fRange, iMaxCount, workHits_, bValpurgis);

			for (const HitEnemy& hit : workHits_)
			{
				const auto& part = hit.stResult_; // 実際に当たった部位と命中位置。
				const float fDamageRate = part.fDamageRate_ * pWeapon->CalcFalloffRate(part.fDistance_); // 部位と距離によるダメージ倍率。
				const int iDamage = static_cast<int>(pWeapon->GetAttackPower() * fDamageRate); // 武器の固有効果を適用する前のダメージ。
				pPlayer_->DealBulletDamage(hit.pEnemy_, iDamage, part.vHitPoint_, workShotDir_, part.enPart_ == nsCombat::EnHitPart::Head);
			}

			/* 解放弾は貫通数を使い切るまで奥へ伸びる。*/
			if (!workHits_.empty() && (!bAwakened || static_cast<int>(workHits_.size()) == iMaxCount))
				vRayEnd = workHits_.back().stResult_.vHitPoint_;

			/* 散弾は見た目の線を1本にまとめる（命中はペレットごと）。*/
			if (bDrawTracer)
				nsWeapon::Tracer::Spawn(vMuzzlePos, vRayEnd, bAwakened);
		}	
	}
}
