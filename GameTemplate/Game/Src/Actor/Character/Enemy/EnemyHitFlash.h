#pragma once
#include "Src/Actor/Character/Common/CharacterModel.h"

namespace nsApp
{
	namespace nsActor
	{
		/**
		 * @file   EnemyHitFlash.h
		 * @brief  流血OFF時の被弾赤点滅。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/18: 新規作成日。
		 */
		class EnemyHitFlash
		{
		public:
			/*コンストラクタとデストラクタ。 */
			EnemyHitFlash() = default;
			~EnemyHitFlash() = default;

			/**
			 * @brief 被弾したので点滅を始める。
			 */
			void Notify();

			/**
			 * @brief 点滅を1フレーム進める。
			 * @param model 対象モデル。
			 * @param deltaTime 経過秒。
			 */
			void Update(CharacterModel& model, float deltaTime);


		private:
			float timer_ = 0.0f;	//! 残り秒。0で消灯。
		};
	}
}