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
	const float GROUND_RAY_UP = 80.0f; //! 床取りレイをヒット位置より上へ出す量(cm)。
	const float GROUND_RAY_DOWN = 1000.0f; //! 床取りレイを下へ出す量(cm)。
	const float GROUND_OFFSET = 2.0f; //! 床めり込み防止で少し上げる量(cm)。
}


namespace nsApp
{
	namespace nsActor
	{
		void BileGlob::Setup(const Vector3& pos, const Vector3& velocity, ICharacter* victim)
		{
			/* 発射位置と初速を覚える。*/
			position_ = pos;
			velocity_ = velocity;

			/* 床のダメージ対象を覚える。nullptr でも発射はする。*/
			victim_ = victim;
		}


		bool BileGlob::Start()
		{
			/* 玉モデルを置く。Y-up、実寸なので等倍。*/
			modelRender_.Init(GLOB_MODEL_PATH, nullptr, 0, enModelUpAxisY);

			/* 初期の拡縮と位置をモデルへ反映する。*/
			modelRender_.SetScale(scale_);
			modelRender_.SetPosition(position_);
			modelRender_.Update();
			return true;
		}


		void BileGlob::Update()
		{
			/* ポーズ中は止める。*/
			if (nsSystem::IsGamePaused())
				return;

			/* 今フレームの経過時間を覚える。*/
			deltaTime_ = g_gameTime->GetFrameDeltaTime();

			/* 着地前は飛ばす。着地後は潰してから差し替える。*/
			if (!isLanded_)
				UpdateFlight();
			else
				UpdateSquash();

			/* 位置と拡縮をモデルへ反映する。*/
			ApplyModelTransform();
		}


		void BileGlob::Render(RenderContext& rc)
		{
			/* 玉を描画する。*/
			modelRender_.Draw(rc);
		}


		void BileGlob::UpdateSquash()
		{
			/* 潰し時間を進める。*/
			squashTimer_ += deltaTime_;

			/* 0〜1 に正規化する。*/
			squashRate_ = squashTimer_ / SQUASH_DURATION;
			if (squashRate_ > 1.0f)
				squashRate_ = 1.0f;

			/* 縦を潰して横を広げる。*/
			scale_.x = 1.0f + (SQUASH_XZ - 1.0f) * squashRate_;
			scale_.z = scale_.x;
			scale_.y = 1.0f + (SQUASH_Y - 1.0f) * squashRate_;

			/* 潰し終わったら puddle に差し替える。*/
			if (squashTimer_ >= SQUASH_DURATION)
				SpawnPuddleAndDelete();
		}


		void BileGlob::ApplyModelTransform()
		{
			/* 位置と拡縮をモデルへ反映する。*/
			modelRender_.SetPosition(position_);
			modelRender_.SetScale(scale_);
			modelRender_.Update();
		}


		void BileGlob::SpawnPuddleAndDelete()
		{
			/* 同じ位置に床を出す。*/
			BilePuddle* puddle = NewGO<BilePuddle>(0, "bilePuddle");
			puddle->Setup(position_, victim_);

			/* 玉は同じフレームで消す。メッシュ変形はしない。*/
			DeleteGO(this);
		}


		void BileGlob::UpdateFlight()
		{
			/* 前フレームの位置をレイの始点にする。*/
			fromPosition_ = position_;

			/* 重力で放物線を描く。*/
			velocity_.y -= GRAVITY * deltaTime_;
			position_ += velocity_ * deltaTime_;

			/* 移動線で物を取る。*/
			flightHit_ = raycastQuery_.Trace(fromPosition_, position_);
			if (flightHit_.bHit_)
			{
				/* 上昇中は自分や壁への誤爆なので、突き抜けて飛ばす。*/
				if (velocity_.y > 0.0f)
					return;

				/* 当たったXZの真下の床へ落とす。取れなければ床を出さずに消す。*/
				position_ = flightHit_.vHitPos_;
				if (!SnapToGround(position_))
				{
					DeleteGO(this);
					return;
				}

				velocity_ = Vector3::Zero;
				isLanded_ = true;
				squashTimer_ = 0.0f;
				return;
			}

			/* 何にも当たらないまま飛び続けるのを止める。*/
			squashTimer_ += deltaTime_;
			if (squashTimer_ >= MAX_FLIGHT_TIME)
				DeleteGO(this);
		}


		bool BileGlob::SnapToGround(Vector3& pos)
		{
			/* スポナーと同じく、少し上から真下へ床を取る。*/
			groundFrom_ = pos;
			groundFrom_.y += GROUND_RAY_UP;
			groundTo_ = pos;
			groundTo_.y -= GROUND_RAY_DOWN;

			flightHit_ = raycastQuery_.Trace(groundFrom_, groundTo_);
			if (!flightHit_.bHit_)
				return false;

			pos = flightHit_.vHitPos_;
			pos.y += GROUND_OFFSET;
			return true;
		}
	}
}