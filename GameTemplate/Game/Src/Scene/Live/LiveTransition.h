#pragma once
#include "Src/Scene/IScene.h"

namespace nsApp
{
	namespace nsScene
	{
		class GameFlow;

		/**
		 * @file   LiveTransition.h
		 * @brief  ウイニングライブへ入るとき・ライブからタイトルへ戻るときの、ダイヤモンドワイプとローディング画面。
		 * @author Izumida Kiryu
		 * @date   2026/11/17
		 * @details シーンとは別のゲームオブジェクトとして作り、シーンが切り替わっても残る(シーンより手前に描く)。
		 *          流れ: 閉じる(ひし形で画面を覆う) → 次のシーンへ切り替える → 読み込みを待つ(ローディング表示) → 開く → 自分を消す。
		 *          ライブへ入るときは、ライブの踊り手と曲がそろうまで待ち、そろった数を表示する。
		 *          前作(LLSIFAS)の Loading と同じ作り。本編へ入るときの LoadingScene(山口さん担当)とは別物。
		 */
		class LiveTransition : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			LiveTransition() = default;
			virtual ~LiveTransition() = default;


		public:
			/**
			 * @brief 遷移を始める。NewGO の直後に1回だけ呼ぶ。
			 * @param pGameFlow    シーンを切り替える GameFlow。
			 * @param enNext       次のシーン。
			 * @param bIsStartClosed 画面がすでに暗いときは true(閉じるワイプを飛ばして、覆った状態から始める)。
			 */
			void Begin(GameFlow* pGameFlow, EnSceneID enNext, bool bIsStartClosed);

			/* ライフサイクル。*/
			void Update() override;
			void Render(RenderContext& rc) override;

			/**
			 * @brief まだ画面を覆っているか(開き始める前か)。
			 * @details ライブはこれが false になってから曲を流し始める(幕の裏で曲が始まらないように)。
			 */
			inline bool IsCovering() const
			{
				return enStep_ != EnStep::Open;
			}


		public:
			/* 描く順。シーン(0)や UI より手前に描くため、大きい番号で作る。*/
			static constexpr int iPriority_ = 200;
			static constexpr const char* sObjectName_ = "liveTransition";	//! ゲームオブジェクトの名前(FindGO で探す)。


		private:
			/**
			 * @enum EnStep
			 * @brief 遷移の段階。
			 */
			enum class EnStep : uint8_t
			{
				Close,	//! ひし形で画面を覆っている。
				Change,	//! 次のシーンへ切り替える(1フレーム)。
				Load,	//! 次のシーンの読み込みを待っている。
				Open,	//! ひし形を開いている。
			};

			/**
			 * @brief 次のシーンの読み込みが終わったか。
			 */
			bool IsNextReady() const;

			/**
			 * @brief ローディング表示(文字・点・回るひし形・進み具合)を更新する。
			 */
			void UpdateLoadingView(float fDeltaTime);


		private:
			GameFlow* pGameFlow_ = nullptr;		//! シーンを切り替える GameFlow。
			EnSceneID enNext_ = EnSceneID::Title;	//! 次のシーン。
			EnStep enStep_ = EnStep::Close;		//! 今の段階。
			float fStepTimer_ = 0.0f;			//! 今の段階に入ってからの秒数。
			float fTotalTimer_ = 0.0f;			//! 遷移を始めてからの秒数(点の明滅などに使う)。
			float fProgress_ = 0.0f;			//! ワイプの進み(0: 開いている 〜 1: 覆っている)。

			DiamondWipe stWipe_;				//! ひし形のワイプ。
			FontRender stLoadingFont_;			//! 「NOW LOADING」と点。
			FontRender stCountFont_;			//! 読み込んだ数(ライブへ入るとき)。
			SpriteRender stSpinner_;			//! 回るひし形。
		};
	}
}
