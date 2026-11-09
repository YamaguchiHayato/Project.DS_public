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
		 * @date   2026/11/09: 新規作成日。
		 */
		class BileGlob : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			BileGlob() = default;
			virtual ~BileGlob() = default;


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;

			/**
			 * @brief 発射開始の位置・速度と、床になったときのダメージ対象を設定する。
			 *        NewGO 直後（Start より前）に呼ぶ。
			 * @param vPos 発射位置。
			 * @param vVelocity 初速。
			 * @param pVictim 床の持続ダメージを受ける対象。FindGO しないために渡す。
			 */
			void Setup(const Vector3& vPos, const Vector3& vVelocity, ICharacter* pVictim);


		private:
			/**
			 * @brief 重力で飛ばし、レイで着地を取る。
			 * @param fDeltaTime 1フレームの経過時間（秒）。
			 */
			void UpdateFlight(float fDeltaTime);

			/**
			 * @brief 着地後に玉を潰してから puddle へ差し替える。
			 * @param fDeltaTime 1フレームの経過時間（秒）。
			 */
			void UpdateSquash(float fDeltaTime);

			/**
			 * @brief モデルの位置と拡縮を反映する。
			 */
			void ApplyModelTransform();

			/**
			 * @brief 自分を消して、同じ位置に puddle を出す。
			 */
			void SpawnPuddleAndDelete();


		private:
			ModelRender stModelRender_; //! 玉のモデル。
			nsSystem::RaycastQuery stRaycastQuery_; //! 着地判定用のレイ。
			Vector3 vPosition_ = Vector3::Zero; //! 現在位置。
			Vector3 vVelocity_ = Vector3::Zero; //! 速度。
			Vector3 vScale_ = Vector3::One; //! 表示倍率。着地後に潰す。
			ICharacter* pVictim_ = nullptr; //! puddle へ渡すダメージ対象。
			bool bIsLanded_ = false; //! 着地したか。
			float fSquashTimer_ = 0.0f; //! 着地してからの経過時間（秒）。
		};
	}
}