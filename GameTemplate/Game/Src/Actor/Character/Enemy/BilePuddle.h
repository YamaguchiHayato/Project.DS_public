#pragma once

#include "Src/Actor/Character/ICharacter.h"

namespace nsApp
{
	namespace nsActor
	{
		/**
		 * @file   BilePuddle.h
		 * @brief  着地した吐しゃ物の床。一定時間残り、範囲内の対象へ持続ダメージを与える。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/09
		 */
		class BilePuddle : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			BilePuddle() = default;
			virtual ~BilePuddle() = default;


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;

			/**
			 * @brief 床を出す位置とダメージ対象を設定する。
			 *        NewGO 直後（Start より前）に呼ぶ。
			 * @param vPos 着地点。ピボットは底面中心。
			 * @param pVictim 持続ダメージを受ける対象。プレイヤーだけ渡す。
			 */
			void Setup(const Vector3& vPos, ICharacter* pVictim);


		private:
			/**
			 * @brief 出現時の拡縮アニメを進める。
			 * @param fDeltaTime 1フレームの経過時間（秒）。
			 */
			void UpdateScaleIn(float fDeltaTime);

			/**
			 * @brief 範囲内なら一定間隔でダメージを与える。
			 * @param fDeltaTime 1フレームの経過時間（秒）。
			 */
			void UpdateDamage(float fDeltaTime);

			/**
			 * @brief モデルの位置と拡縮を反映する。
			 */
			void ApplyModelTransform();

			/**
			 * @brief 生存リストから外して消す。
			 */
			void Expire();


		private:
			ModelRender stModelRender_; //! 床のモデル。
			Vector3 vPosition_ = Vector3::Zero; //! 着地点。
			Vector3 vScale_ = Vector3::One; //! 表示倍率。出現時に伸ばす。
			ICharacter* pVictim_ = nullptr; //! ダメージ対象。
			float fLifeTimer_ = 0.0f; //! 出現してからの経過時間（秒）。
			float fTickTimer_ = 0.0f; //! 次のダメージまでの残り時間（秒）。
		};
	}
}