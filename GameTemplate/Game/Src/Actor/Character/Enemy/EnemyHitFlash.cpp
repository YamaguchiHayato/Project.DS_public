#include "stdafx.h"
#include "EnemyHitFlash.h"

namespace
{
	const float HIT_FLASH_DURATION = 0.12f;					//! 点滅の長さ(秒)。
	const float RIM_STRENGTH = 2.5f;						//! リムの強さ。
	const float RIM_POWER = 2.0f;							//! リムの絞り。
	const Vector3 RIM_COLOR = { 1.0f, 0.05f, 0.05f };		//! 赤。
}

namespace nsApp
{
	namespace nsActor
	{
		void EnemyHitFlash::Notify()
		{
			/* 被弾したので点滅を始める。*/
			timer_ = HIT_FLASH_DURATION;
		}


		void EnemyHitFlash::Update(CharacterModel& model, float deltaTime)
		{
			/* モデルの描画コンポーネントを取得する。*/
			ModelRender* pRender = model.GetModelRender();
			if (pRender == nullptr)
				return;

			/* 点滅が終わったらリムライトを消す。*/
			if (timer_ <= 0.0f)
			{
				pRender->SetRimLight(0.0f, 1.0f, Vector3::Zero);
				return;
			}

			/* 点滅中はリムライトを赤く光らせる。*/
			timer_ -= deltaTime;
			if (timer_ > 0.0f)
				pRender->SetRimLight(RIM_STRENGTH, RIM_POWER, RIM_COLOR);

			/* 点滅が終わったらリムライトを消す。*/
			else
			{
				timer_ = 0.0f;
				pRender->SetRimLight(0.0f, 1.0f, Vector3::Zero);
			}
		}
	}
}