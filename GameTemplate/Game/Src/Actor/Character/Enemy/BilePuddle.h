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
		 * @date   2026/11/10
		 */
		class BilePuddle : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			BilePuddle() = default;
			virtual ~BilePuddle() = default;


		public:
			/* ライフサイクル。*/
			/**
			 * @brief 初期化処理。
			 * @return 初期化に成功したら true。
			 */
			bool Start() override;

			/**
			 * @brief 更新処理。
			 */
			void Update() override;

			/**
			 * @brief 描画処理。
			 * @param rc レンダリングコンテキスト。
			 */
			void Render(RenderContext& rc) override;

			/**
			 * @brief 床を出す位置とダメージ対象を設定する。
			 * @details NewGO 直後（Start より前）に呼ぶ。
			 * @param pos 着地点。ピボットは底面中心。
			 * @param victim 持続ダメージを受ける対象。プレイヤーだけ渡す。
			 */
			void Setup(const Vector3& pos, ICharacter* victim);


		private:
			/**
			 * @brief 出現時の拡縮アニメを進める。
			 */
			void UpdateScaleIn();

			/**
			 * @brief 範囲内なら一定間隔でダメージを与える。
			 */
			void UpdateDamage();

			/**
			 * @brief モデルの位置と拡縮を反映する。
			 */
			void ApplyModelTransform();

			/**
			 * @brief 生存リストから外して消す。
			 */
			void Expire();


		private:
			ModelRender modelRender_; //! 床のモデル。
			Vector3 position_ = Vector3::Zero; //! 着地点。
			Vector3 scale_ = Vector3::One; //! 表示倍率。
			Vector3 toVictim_ = Vector3::Zero; //! 対象への水平ベクトル。
			ICharacter* victim_ = nullptr; //! ダメージ対象。
			float lifeTimer_ = 0.0f; //! 出現してからの経過時間（秒）。
			float tickTimer_ = 0.0f; //! 次のダメージまでの残り時間（秒）。
			float scaleRate_ = 0.0f; //! 出現拡縮の 0〜1。
			float deltaTime_ = 0.0f; //! 今フレームの経過時間（秒）。
		};
	}
}