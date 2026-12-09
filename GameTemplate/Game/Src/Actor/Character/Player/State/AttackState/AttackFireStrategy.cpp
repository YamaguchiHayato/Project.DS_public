#include "stdafx.h"
#include "AttackFireStrategy.h"
#include "Src/Actor/Character/Player/Player.h"
#include "Weapon.h"

namespace
{
	const float MUZZLE_FORWARD = 50.0f;
	const float MUZZLE_RIGHT = 40.0f;
	const float MUZZLE_DOWN = -32.0f;
}

namespace nsApp
{
	namespace nsActor
	{
		void AttackFireStrategy::Execute(Player* pPlayer, float deltaTime)
		{
			/*  null なら実装しない。*/
			if (pPlayer == nullptr)
				return;

			/* 照準方向を取得する。*/
			workAimDir_ = pPlayer->GetLookDirection();

			/* 武器を持っていなければ撃てない。*/
			auto& inventory = pPlayer->GetWeaponInventory(); // 現在の武器の確認と発射に使う所持武器。
			auto* pWeapon = inventory.GetCurrentWeapon(); // 射撃入力を受け付ける武器。
			if (pWeapon == nullptr)
				return;

			/* スライド中は空撃ちによる自動リロードも始めない。*/
			if (pPlayer->GetValpurgis().SlidThisFrame() && !pWeapon->HasAmmoToFire())
				return;

			/* フルオートとヴァルプルギスは、射撃ボタンを押している間だけ次の射撃を始める。*/
			const auto& intent = pPlayer->GetIntent(); // 単押しと長押しを判別するフレーム入力。
			const bool bFireWhileHeld = pWeapon->IsFullAuto() || pWeapon->GetType() == nsWeapon::EnWeaponType::DualHandgun; // 長押し中に次の射撃を始められる武器か。
			workWantFire_ = bFireWhileHeld ? intent.bFirePress_ : intent.bFireTrigger_;

			/* バースト射撃中ならボタンを離しても撃ち続ける。*/
			if (pWeapon->IsBurstPending())
				workWantFire_ = true;

			/* 射撃したいけど弾が無い場合はリロードする。*/
			if (!workWantFire_)
				return;

			/*
			 * この1発がどちらの銃口から出るかを決める。
			 * 二丁持ちは撃つたびに左右が入れ替わるので、横へずらす向きもそれに合わせる。
			 * 1丁の銃は常に右のまま。
			 */
			workMuzzleSideSign_ = pWeapon->IsNextMuzzleLeft() ? -1.0f : 1.0f;

			/* 銃口の位置を計算する。目の位置から左右にずらして、照準方向に前方へずらす。さらに下にずらす。*/
			workEyePos_ = pPlayer->GetEyePosition();
			workMuzzleRight_ = { cosf(pPlayer->GetCameraYaw()), 0.0f, -sinf(pPlayer->GetCameraYaw()) };
			workMuzzlePos_ = workEyePos_;
			workMuzzlePos_ += workMuzzleRight_ * (MUZZLE_RIGHT * workMuzzleSideSign_);
			workMuzzlePos_ += workAimDir_ * MUZZLE_FORWARD;
			workMuzzlePos_.y += MUZZLE_DOWN;

			/*
			 * 一人称の腕で銃を持っているときは、画面に出している銃の銃口から出す。
			 * 上の目安の位置は、三人称と、腕を読めず銃だけを浮かせているときに使う。
			 */
			pPlayer->GetViewMuzzlePosition(workMuzzleSideSign_ < 0.0f ? 1 : 0, workMuzzlePos_);

			/* 射撃する。弾が無ければ撃てない。*/
			if (!inventory.Fire(workMuzzlePos_, workAimDir_))
				return;

			/* 射撃の反動を加える。*/
			pPlayer->ApplyFireRecoil(pWeapon);
			const bool bValpurgis = pWeapon->GetType() == nsWeapon::EnWeaponType::DualHandgun; // 集中射撃の補正対象か。
			const float fSpreadScale = bValpurgis ? pPlayer->GetValpurgis().GetFireSpreadScale() : 1.0f; // 1発で増える拡散の倍率。
			pPlayer->AddSpreadShot(pWeapon->GetSpreadPerShot() * fSpreadScale);

			/* 拡散が最大値を超えないようにする。*/
			if (pPlayer->GetSpreadShot() > pWeapon->GetMaxSpreadShot())
				pPlayer->SetSpreadShot(pWeapon->GetMaxSpreadShot());

			/* 射撃イベントを発行する。*/
			pPlayer->PublishGameEvent(nsEvent::EnGameEvent::WeaponFired, workMuzzlePos_, workAimDir_);

			/*
			 * 弾を撃つ。散弾は命中を複数回、見た目のトレーサーは先頭の1本だけ。
			 * 敵一覧はペレットの外で1回だけ集め、各 FireHitScan はキャッシュを参照する。
			 */
			const int iPelletCount = pWeapon->GetPelletCount();
			pPlayer->PrepareEnemyHitCache();
			for (workPelletIndex_ = 0; workPelletIndex_ < iPelletCount; workPelletIndex_++)
				pPlayer->FireHitScan(pWeapon, workEyePos_, workMuzzlePos_, workAimDir_, workPelletIndex_ == 0);
			pPlayer->ClearEnemyHitCache();
		}
	}
}
