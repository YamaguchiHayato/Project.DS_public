#pragma once

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @file   LoadingCircleSweep.h
		 * @brief  ローディング穴用。球表面をなでる薄い爪型ハイライト。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/17: 新規作成日。
		 */
		class LoadingCircleSweep : public IRender
		{
		public:
			/**
			 * @brief LoadingCircleSweep.fx の b1 に渡す定数。並べを fx 側と揃える。
			 */
			struct SweepCB
			{
				float sweepT = 0.0f;		//! 0〜1。光の進み。
				float clawSharp = 4.0f;		//! 大きいほど細い爪。
				float clawGain = 1.8f;		//! 明るさの倍率。
				float sweepSpeed = 0.0f;	//! 0〜1。速いほど弧が長い。
			};


		public:
			/* コンストラクタとデストラクタ。*/
			LoadingCircleSweep() = default;
			virtual ~LoadingCircleSweep() = default;


		public:
			/**
			 * @brief 画像と専用シェーダーで初期化する。
			 * @param filePath 乗算しやすい白い画像など。
			 * @param size 穴に合わせた一辺。
			 * @param fxPath ハイライト用シェーダー。
			 */
			void Init(const char* filePath,float size, const char* fxPath = "Assets/shader/Loading/LoadingCircleSweep.fx");

			/**
			 * @brief 時間を進め、ハイライト位置を更新する。
			 * @param deltaTime 経過秒。
			 */
			void Update(float deltaTime);

			/**
			 * @brief 描画キューへ登録する。
			 * @param rc レンダリングコンテキスト。
			 */
			void Draw(RenderContext& rc);

			/**
			 * @brief 穴の中心へ置く。
			 * @param position ワールド（UI）座標。
			 */
			void SetPosition(const Vector3& position);

			/**
			 * @brief 乗算色を設定する。
			 * @param color RGBA。水色などを掛ける。
			 */
			void SetMulColor(const Vector4& color);

			/**
			 * @brief 爪の細さを設定する。
			 * @param value 大きいほど細い。
			 */
			void SetClawSharp(float value);

			/**
			 * @brief 明るさの倍率を設定する。
			 * @param value 大きいほど明るい。
			 */
			void SetClawGain(float value);

			/**
			 * @brief 左→右の周期を設定する。
			 * @param seconds 1周の秒数。
			 */
			void SetPeriod(float seconds);


		private:
			/**
			 * @brief 2D 描画。レンダリングエンジンから呼ばれる。
			 */
			void OnRender2D(RenderContext& rc) override;


		private:
			Sprite sprite_;									//! 描画本体。
			SweepCB sweepCB_;								//! fx の b1 へ渡す値。
			Vector3 position_ = Vector3::Zero;				//! 表示位置（穴の中心）。
			Vector3 scale_ = Vector3::One;					//! 表示スケール。
			Vector2 pivot_ = { 0.5f, 0.5f };				//! 中心ピボット。
			float sweepTime_ = 0.0f;						//! 経過時間の積み上げ。
			float period_ = 1.8f;							//! 左→右の周期(秒)。
			float prevEasedT_ = 0.0f;						//! 1フレーム前の加減速済み進み（差分用）。
		};
	}
}