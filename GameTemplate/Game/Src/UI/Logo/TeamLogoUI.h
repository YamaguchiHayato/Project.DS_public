/**
 * @file    TeamLogoUI.h
 * @brief   起動ロゴ「Gremory Games」の2Dアニメーション演出クラスの宣言。
 * @details UICanvas と ImageUI を用いて、背景・発光エフェクト・ロゴ各パーツ・フェード幕をレイヤー合成する。
 * @author  Yamaguchi Hayato
 * @date    2026/12/04: 新規作成日。
 */
#pragma once
#include <memory>
#include "src/UI/InGame/UIBase.h"

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @class   TeamLogoUI
		 * @brief   起動ロゴの2D演出を制御するUIオブジェクト。
		 * @details シーン側で NewGO して生成し、IsFinished() が true になったタイミングで次シーンへ遷移する。
		 */
		class TeamLogoUI : public IGameObject
		{
		public:
			/**
			 * @brief デフォルトコンストラクタ。
			 */
			TeamLogoUI() = default;

			/**
			 * @brief デストラクタ（リソース解放は UICanvas 側のデストラクタに委譲する）。
			 */
			virtual ~TeamLogoUI() = default;


		public:
			/**
			 * @brief  初期化処理。全レイヤーの構築と経過時間 0.0 秒時点の初期状態反映を行う。
			 * @return 初期化が正常に完了したら true。
			 */
			bool Start() override;

			/**
			 * @brief 毎フレームの更新処理。経過時間を加算し、各パーツのアニメーションを更新する。
			 */
			void Update() override;

			/**
			 * @brief 描画処理。構築済みの UICanvas を通じて全レイヤーを画面へ描画する。
			 * @param rc 描画に使用するレンダーコンテキスト。
			 */
			void Render(RenderContext& rc) override;


		public:
			/**
			 * @brief  ロゴ演出が完了し、タイトル画面など次のシーンへ遷移してよいかを取得する。
			 * @return 演出が終了済み（またはスキップ済み）なら true。
			 */
			inline bool IsFinished() const
			{
				return finished_;
			}

			/**
			 * @brief ユーザー入力による演出スキップを要求する。次回の Update() で即座に終了状態へ移行する。
			 */
			inline void RequestSkip()
			{
				skipRequested_ = true;
			}


		private:
			/**
			 * @brief 親キャンバスを生成し、背景から最前面フェード幕までの各 ImageUI を描画順（奥→手前）に構築する。
			 */
			void BuildLayers();

			/**
			 * @brief 現在の経過時間（time_）に応じて、フェード・発光・笑い・心電図の各タイムラインを一括適用する。
			 */
			void ApplyTimeline();

			/**
			 * @brief 開始直後のフェードインと終了前のフェードアウト（最前面の黒幕アルファ値）を更新する。
			 */
			void UpdateFade();

			/**
			 * @brief 紫の目のネオンピンク発光（点灯の立ち上がりと脈動アニメーション）を更新する。
			 */
			void UpdateEyeGlow();

			/**
			 * @brief 頭蓋骨の仰け反り・振動と、それに追従する下あごの開閉モーションを更新する。
			 */
			void UpdateLaughMotion();

			/**
			 * @brief 心電図の左右水平ライン伸長と、波形・ラインのネオンピンク発光を更新する。
			 */
			void UpdateWaveEffect();


		private:
			std::unique_ptr<UICanvas> canvas_;	//!< 全UIパーツを統括する親キャンバス。

			/* 背景・心電図エフェクト系レイヤー（奥側）。*/
			ImageUI* backdrop_ = nullptr;		//!< 最背面に敷くダークカラーの背景。
			ImageUI* waveLineLeft_ = nullptr;	//!< 心電図の左端から外側へ伸びる水平ライン。
			ImageUI* waveLineRight_ = nullptr;	//!< 心電図の右端から外側へ伸びる水平ライン。
			ImageUI* waveGlow_ = nullptr;		//!< 心電図波形の背後に重ねるピンク発光レイヤー。

			/* ロゴ本体レイヤー（中間）。*/
			ImageUI* text_ = nullptr;			//!< チーム名「Gremory Games」の文字画像。
			ImageUI* wave_ = nullptr;			//!< 左右の心電図波形本体。
			ImageUI* jaw_ = nullptr;			//!< 回転・開閉する下あごパーツ。
			ImageUI* skull_ = nullptr;			//!< 首の付け根を軸に仰け反る頭蓋骨本体。
			ImageUI* eyesGlow_ = nullptr;		//!< 両目の周囲に広がる外周ネオンピンク光彩。
			ImageUI* eyes_ = nullptr;			//!< 両目の芯となるコア発光レイヤー。

			/* 最前面オーバーレイ。*/
			ImageUI* fade_ = nullptr;			//!< フェードイン・フェードアウト制御用の全画面黒幕。

			/* 再生状態管理フラグ・タイマー。*/
			float time_ = 0.0f;					//!< 演出開始からの経過時間（秒）。
			bool skipRequested_ = false;		//!< 外部からスキップが要求されたかどうかのフラグ。
			bool finished_ = false;				//!< 全タイムラインが終了したかどうかのフラグ。
		};
	}
}