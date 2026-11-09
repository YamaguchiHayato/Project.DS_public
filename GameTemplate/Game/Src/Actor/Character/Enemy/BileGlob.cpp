#include "stdafx.h"
#include "BileGlob.h"
#include "BilePuddle.h"
#include "Src/System/GamePause.h"

namespace
{
	const char* GLOB_MODEL_PATH = "Assets/modelData/zombie/Bite/vomit_sphere.tkm"; //! 玉の tkm。
	const float GRAVITY = 980.0f; //! 重力加速度。
	const float SQUASH_DURATION = 0.12f; //! 着地後に潰してから差し替える時間（秒）。
	const float SQUASH_Y = 0.2f; //! 潰したときの縦倍率。
	const float SQUASH_XZ = 1.6f; //! 潰したときの横倍率。
	const float MAX_FLIGHT_TIME = 4.0f; //! 飛ばし過ぎ防止。この秒数で消す。
}

namespace nsApp
{
	namespace nsActor
	{
		void BileGlob::Setup(const Vector3& vPos, const Vector3& vVelocity, ICharacter* pVictim)
		{
			/* 発射位置と初速を覚える。*/
			vPosition_ = vPos;
			vVelocity_ = vVelocity;

			/* 床のダメージ対象を覚える。nullptr でも発射はする。*/
			pVictim_ = pVictim;
		}


		bool BileGlob::Start()
		{
			/* 玉モデルを置く。Y-up、実寸なので等倍。*/
			stModelRender_.Init(GLOB_MODEL_PATH, nullptr, 0, enModelUpAxisY);
			stModelRender_.SetScale(vScale_);
			stModelRender_.SetPosition(vPosition_);
			stModelRender_.Update();
			return true;
		}


		void BileGlob::Update()
		{
			/* ポーズ中は止めない。*/
			if (nsSystem::IsGamePaused())
				return;

			const float fDeltaTime = g_gameTime->GetFrameDeltaTime();

			/* 着地前は飛ばす。着地後は潰してから差し替える。*/
			if (!bIsLanded_)
				UpdateFlight(fDeltaTime);
			else
				UpdateSquash(fDeltaTime);

			ApplyModelTransform();
		}


		void BileGlob::Render(RenderContext& rc)
		{
			/* 玉を描画する。*/
			stModelRender_.Draw(rc);
		}


		void BileGlob::UpdateFlight(float fDeltaTime)
		{
			/* 前フレームの位置を始点にする。*/
			const Vector3 vFrom = vPosition_;

			/* 重力で放物線を描く。*/
			vVelocity_.y -= GRAVITY * fDeltaTime;
			vPosition_ += vVelocity_ * fDeltaTime;

			/* 移動線で壁と床を取る。*/
			const nsSystem::RaycastHit stHit = stRaycastQuery_.Trace(vFrom, vPosition_);
			if (stHit.bHit_)
			{
				vPosition_ = stHit.vHitPos_;
				vVelocity_ = Vector3::Zero;
				bIsLanded_ = true;
				fSquashTimer_ = 0.0f;
				return;
			}

			/* 何にも当たらないまま飛び続けるのを止める。*/
			fSquashTimer_ += fDeltaTime;
			if (fSquashTimer_ >= MAX_FLIGHT_TIME)
				DeleteGO(this);
		}


		void BileGlob::UpdateSquash(float fDeltaTime)
		{
			/* 潰し時間を進める。*/
			fSquashTimer_ += fDeltaTime;

			/* 0〜1 に正規化する。*/
			float fRate = fSquashTimer_ / SQUASH_DURATION;
			if (fRate > 1.0f)
				fRate = 1.0f;

			/* 縦を潰して横を広げる。*/
			vScale_.x = 1.0f + (SQUASH_XZ - 1.0f) * fRate;
			vScale_.z = vScale_.x;
			vScale_.y = 1.0f + (SQUASH_Y - 1.0f) * fRate;

			/* 潰し終わったら puddle に差し替える。*/
			if (fSquashTimer_ >= SQUASH_DURATION)
				SpawnPuddleAndDelete();
		}


		void BileGlob::ApplyModelTransform()
		{
			/* 位置と拡縮をモデルへ反映する。*/
			stModelRender_.SetPosition(vPosition_);
			stModelRender_.SetScale(vScale_);
			stModelRender_.Update();
		}


		void BileGlob::SpawnPuddleAndDelete()
		{
			/* 同じ位置に床を出す。*/
			BilePuddle* pPuddle = NewGO<BilePuddle>(0, "bilePuddle");
			pPuddle->Setup(vPosition_, pVictim_);

			/* 玉は同じフレームで消す。メッシュ変形はしない。*/
			DeleteGO(this);
		}
	}
}