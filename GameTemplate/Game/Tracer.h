#pragma once

namespace nsApp
{
	namespace nsWeapon
	{
		/**
		 * @file   Tracer.h
		 * @brief  ヒットスキャン射撃の「見せるためだけ」の曳光弾(トレーサー)。
		 * @details 銃口→着弾点(または最大射程)へ細長いモデルを一瞬だけ表示し、すぐ消える。
		 *          当たり判定はしない(命中判定は Player 側のレイで別途行う)。
		 *          モデル Init はプール生成時に1回だけ行い、発射のたびに NewGO / Init しない。
		 * @author Izumida Kiryu
		 * @date   2026/08/20
		 * @date   2026/12/09: プール再利用。寿命切れで DeleteGO せず非アクティブへ戻す。
		 */
		class Tracer : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			Tracer() = default;
			~Tracer() = default;


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;

			/**
			 * @brief 表示する区間を設定し、アクティブにする。
			 * @param vStart 始点(銃口)。
			 * @param vEnd 終点(着弾点または最大射程の位置)。
			 * @param bAwakened 解放中の弾道表示を使うか。
			 */
			void Setup(const Vector3& vStart, const Vector3& vEnd, bool bAwakened = false);

			/**
			 * @brief 表示中か。
			 * @return アクティブなら true。
			 */
			inline bool IsActive() const
			{
				return bIsActive_;
			}

			/**
			 * @brief プールから借りて表示する（モデル Init は初回だけ）。
			 * @param vStart 始点。
			 * @param vEnd 終点。
			 * @param bAwakened 解放中の見た目か。
			 */
			static void Spawn(const Vector3& vStart, const Vector3& vEnd, bool bAwakened = false);

			/**
			 * @brief プール内のトレーサーをすべて破棄する（シーン退場時）。
			 */
			static void ClearPool();


		private:
			/**
			 * @brief 始点・終点から位置・回転・スケールをモデルへ載せる。
			 */
			void ApplyTransform();


		private:
			ModelRender stModel_;					//! トレーサーのモデル(細長く伸ばして使う)。
			Vector3 vStart_ = Vector3::Zero;		//! 始点(銃口)。
			Vector3 vEnd_ = Vector3::Zero;			//! 終点(着弾点/最大射程)。
			bool bAwakened_ = false;					//! 解放時の弾道表示を使うか。
			bool bIsActive_ = false;					//! 表示中か。false ならプール待機。
			bool bIsModelReady_ = false;				//! モデル Init 済みか。
			float fLifeTimer_ = 0.0f;				//! 残り表示時間(秒)。
		};
	}
}
