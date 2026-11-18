#include "stdafx.h"
#include "EnemyHitFlash.h"


namespace
{
	const float HIT_FLASH_DURATION = 0.12f; //! 点滅の長さ(秒)。
	const float RIM_STRENGTH = 2.5f; //! 点滅の強さ。1.0f で通常のリムライトと同じ明るさ。大きいほど明るくなる。
	const float RIM_POWER = 2.0f; //! 点滅の広がり。1.0f で通常のリムライトと同じ広がり。大きいほど広くなる。
	const Vector3 RIM_COLOR = { 1.0f, 0.05f, 0.05f }; //! 点滅の色。赤っぽい色にする。
}


namespace nsApp
{
	namespace nsActor
	{
		void EnemyHitFlash::Notify()
		{
			/* タイマー時間をセットする。*/
			timer_ = HIT_FLASH_DURATION;
		}



		void EnemyHitFlash::Update(CharacterModel& model,float fDeltaTime)
		{
			/* Renderの情報を取得する。*/
			pFlashModelRender_ = model.GetModelRender();
			if (pFlashModelRender_ == nullptr)
				return;

			if (timer_ <= 0.0f)
			{
				pFlashModelRender_->SetRimLight(0.0f, 1.0f, Vector3::Zero);
				return;
			}

			/* 点滅の強さを計算する。*/
			timer_ -= fDeltaTime;
			if(timer_ > 0.0f)
				pFlashModelRender_->SetRimLight(RIM_STRENGTH, RIM_POWER, RIM_COLOR);
			else
			{
				timer_ = 0.0f;
				pFlashModelRender_->SetRimLight(0.0f, 1.0f, Vector3::Zero);
			}
		}
	}
}