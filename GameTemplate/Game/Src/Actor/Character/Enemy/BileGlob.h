#pragma once

#include "Src/Actor/Character/ICharacter.h"
#include "Src/System/RayTest/RaycastQuery.h"

namespace nsApp
{
	namespace nsActor
	{
		/**
		 * @file   BileGlob.h
		 * @brief  Bite が吐く飛び道具。山なりに飛んで着地し、同じフレームで床の puddle に差し替える。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/10
		 */
		class BileGlob : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			BileGlob() = default;
			virtual ~BileGlob() = default;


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
			 * @brief 発射開始の位置・速度と、床になったときのダメージ対象を設定する。
			 * @details NewGO 直後（Start より前）に呼ぶ。
			 * @param pos 発射位置。
			 * @param velocity 初速。
			 * @param victim 床の持続ダメージを受ける対象。FindGO しないために渡す。
			 */
			void Setup(const Vector3& pos, const Vector3& velocity, ICharacter* victim);


		private:
			/**
			 * @brief 重力で飛ばし、レイで着地を取る。
			 */
			void UpdateFlight();

			/**
			 * @brief 着地後に玉を潰してから puddle へ差し替える。
			 */
			void UpdateSquash();

			/**
			 * @brief モデルの位置と拡縮を反映する。
			 */
			void ApplyModelTransform();

			/**
			 * @brief 自分を消して、同じ位置に puddle を出す。
			 */
			void SpawnPuddleAndDelete();

			/**
			 * @brief 指定位置の真下の床へスナップする。
			 * @param pos スナップする位置。成功したら床の座標に書き換える。
			 * @return 床が取れたら true。
			 */
			bool SnapToGround(Vector3& pos);


		private:
			ModelRender modelRender_; //! 玉のモデル。
			nsSystem::RaycastQuery raycastQuery_; //! 着地判定用のレイ。
			nsSystem::RaycastHit flightHit_; //! 今フレームの着地レイ結果。
			Vector3 position_ = Vector3::Zero; //! 現在位置。
			Vector3 fromPosition_ = Vector3::Zero; //! レイの始点（前フレーム位置）。
			Vector3 velocity_ = Vector3::Zero; //! 速度。
			Vector3 scale_ = Vector3::One; //! 表示倍率。着地後に潰す。
			ICharacter* victim_ = nullptr; //! puddle へ渡すダメージ対象。
			bool isLanded_ = false; //! 着地したか。
			float squashTimer_ = 0.0f; //! 着地してからの経過時間（秒）。飛行中は経過時間にも使う。
			float squashRate_ = 0.0f; //! 潰しの 0〜1。
			float deltaTime_ = 0.0f; //! 今フレームの経過時間（秒）。
			Vector3 groundFrom_ = Vector3::Zero; //! 床取りレイの始点。
			Vector3 groundTo_ = Vector3::Zero; //! 床取りレイの終点。
		};
	}
}