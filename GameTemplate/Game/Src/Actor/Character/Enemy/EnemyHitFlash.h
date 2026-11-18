#pragma once
#include "Src/Actor/Character/Common/CharacterModel.h"

namespace nsApp
{
	namespace nsActor
	{
		/**
		 * @file   EnemyHitFlash.h
		 * @brief  流血OFF時の被弾赤点滅。
		 * @autor Yamaguchi Hayato
		 * @date  2026/11/17: 新規作成日。
		 */
		class EnemyHitFlash
		{
		public:
			/**
			 * @brief 被弾赤点滅の更新。
			 */
			void Notify();

			/**
			 * @brief モデルの点滅を更新する。
			 * @param modelType 点滅させるモデルの種類。
			 * @param deltaTime 点滅時間を更新。
			 */
			void Update(CharacterModel& modelType, float deltaTime);


		private:
			float timer_ = 0.0f; //! 点滅の残り時間。0で点滅なし。
			ModelRender* pFlashModelRender_ = nullptr; //! 点滅させるモデルのレンダラー。
		};
	}
}