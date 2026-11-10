#pragma once
#include "Src/Scene/IScene.h"
#include "Src/UI/Result/ResultBoard.h"

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @file   ResultScene.h
		 * @brief  リザルトシーン。GameFlow が保持する戦績(撃破数・時間・勝敗)からスコアを出し、
		 *         本家のラウンド集計のように数え上げて見せる。入力でタイトルへ戻す。
		 * @author Izumida Kiryu
		 * @date   2026/08/20
		 * @date   2026/11/10: 集計の表示を ResultBoard へ移し、スコアを追加。
		 */
		class ResultScene : public IScene
		{
		public:
			/* コンストラクタとデストラクタ。*/
			ResultScene() = default;
			virtual ~ResultScene() = default;


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;


		private:
			nsUI::ResultBoard stResultBoard_;		//! 集計の表示。
			float fInputGuardTimer_ = 0.0f;			//! 直前入力での即抜けを防ぐ受付猶予タイマー。
		};
	}
}
