#pragma once
#include "Src/Scene/IScene.h"

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @file   WinningLiveScene.h
		 * @brief  ウイニングライブ。クリアしたあと、リザルトから進んでモデルを踊らせる。
		 *         モーションを最後まで流すか Enter でタイトルへ戻る。
		 * @author Izumida Kiryu
		 * @date   2026/11/10
		 * @note   TitleStage との違い:
		 *         TitleStage は構えの静止ポーズを繰り返し、手に銃を持たせ、カメラを横へずらしてメニューと並べる。
		 *         こちらは踊りを一度だけ通しで流し、銃は持たせず、正面からモデル全体を映す。
		 * @todo   今は仮のライブ。曲(ゲームにまだサウンドが無い)・ステージ・カメラワークは未実装。
		 */
		class WinningLiveScene : public IScene
		{
		public:
			/* コンストラクタとデストラクタ。*/
			WinningLiveScene() = default;
			virtual ~WinningLiveScene();


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;


		private:
			/**
			 * @brief モデルと踊りのモーションを読み込む。
			 * @return モデルを読み込めたら true(モーションは無くても true)。
			 */
			bool LoadModel();

			/**
			 * @brief モデルの背丈に合わせて、正面から全身が入るようにカメラを置く。
			 */
			void SetUpCamera();

			/**
			 * @brief 経過時間に合わせて踊りを進める。
			 * @return 踊りが終わったら true。
			 */
			bool UpdateMotion();


		private:
			/* モデル。*/
			PMXLoader stPmxLoader_;			//! PMXの読み込み。
			PMXModel stPmxModel_;			//! 読み込んだモデル。
			PMXRender stPmxRender_;			//! モデルの描画。
			VMDLoader stVmdLoader_;			//! 踊りのモーション。
			float fModelHeight_ = 0.0f;		//! 頂点から測ったモデルの背丈。カメラの寄り引きの基準にする。
			bool bIsLoaded_ = false;		//! モデルを読み込めたか。
			bool bIsRegistered_ = false;	//! 描画エンジンに登録したか。

			/* 踊りの進み。*/
			Stopwatch stMotionClock_;		//! 踊りを進めるための時計。
			float fMotionEndSecond_ = 0.0f;	//! 踊りの終わり(秒)。0ならモーションが無い。

			/* 文字。*/
			FontRender stTitleFont_;		//! 左上の見出し。
			FontRender stGuideFont_;		//! 操作ガイド。

			/* 抜けるときに戻すカメラの値。カメラは他のシーンと共用なので。*/
			Vector3 vSavedCameraPosition_;	//! 来たときのカメラの位置。
			Vector3 vSavedCameraTarget_;	//! 来たときの注視点。
			float fSavedViewAngle_ = 0.0f;	//! 来たときの画角(ラジアン)。
			float fSavedNear_ = 0.0f;		//! 来たときのカメラの手前の面。
			float fSavedFar_ = 0.0f;		//! 来たときのカメラの奥の面。

			float fInputGuardTimer_ = 0.0f;	//! リザルトで押した Enter で即抜けしないための受付猶予タイマー。
			bool bIsLeaving_ = false;		//! タイトルへの切り替えを予約済みか(多重予約防止)。
		};
	}
}
