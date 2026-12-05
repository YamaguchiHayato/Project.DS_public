#pragma once


namespace nsApp
{
	namespace nsActor
	{
		/**
		 * @file   Stage.h
		 * @brief  Stageの生成を行う。
		 * @date:  2026/11/13: ローディング時に扱う関数を追加。
		 * @date   2026/12/04: ロード中に画面が固まらないよう、モデルと当たり判定の作成を1つずつ進める形に変更。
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
			 * @brief  モデルと当たり判定の準備を1つだけ進める（メインスレッド専用）。
			 * @return すべての準備が終わったら true、まだ続きがあるなら false。
			 */
			bool BindStep();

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

			/**
			 * @brief いま何ステップ目まで進んだか（0〜総ステップ数）。
			 */
			inline int GetBindStepIndex() const
			{
				return bindStep_;
			}

			/**
			 * @brief BindStep の総数。
			 */
			static constexpr int GetBindStepCount()
			{
				return 4;
			}


		private:
			/**
			 * @brief ステージ本体モデルを読み込む。
			 */
			void StepStageModel();

			/**
			 * @brief ステージのコリジョン情報を読み込む。
			 */
			void StepCollisionModel();

			/**
			 * @brief ステージの
			 */
			void StepGroundModel();

			/**
			 * @brief 
			 */
			void StepBuildCollisions();


		private:
			/** 順番に実行する準備処理の一覧。*/
			using StageFunc = void(Stage::*)();
			static const StageFunc bindSteps_[];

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

			/** 今どこまで準備が終わったかの番号。*/
			int bindStep_ = 0;
			/** Bind → Bind() をコール済みか。*/
			bool isBuilt_ = false;	
		};
	}
}