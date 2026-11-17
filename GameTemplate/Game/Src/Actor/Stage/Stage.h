#pragma once


namespace nsApp
{
	namespace nsActor
	{
		/**
		 * @file   Stage.h
		 * @brief  Stageの生成を行う。
		 * @date: 2026/11/13: ローディング時に扱う関数を追加。
		 */
		class Stage : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			Stage() = default;
			 ~Stage();


		public:
			/* ライフサイクル。*/
			virtual bool Start();
			virtual void Update();
			virtual void Render(RenderContext& rc);


		public:
			/**
			 * @brief  Init と コリジョンを作成し、Loading中はメインスレッドからコールする。
			 * @return すでに実行が完了しているならfalse 今回は実行の際にtrueにする。
			 */
			bool Bind();

			/**
			 * @brief Bind() をコール済みか。
			 * @return コール判定。
			 */
			inline bool IsBinded() const 
			{
				return isBuilt_;
			}



		private:
			/** ステージモデル　*/
			ModelRender stageModel_;
			/** 当たり判定用モデル */
			ModelRender collisionModel_;
			/** 地面用モデル */
			ModelRender groundModel_;

			/** ステージの静的コリジョン */
			PhysicsStaticObject stageColision_;
			/** 地面の静的コリジョン */
			PhysicsStaticObject groundCollision_;

			/** Bind → Bind() をコール済みか。*/
			bool isBuilt_ = false;	
		};
	}
}