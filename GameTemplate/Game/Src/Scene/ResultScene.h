#pragma once
#include "Src/Scene/IScene.h"
#include "Src/UI/Result/ResultBoard.h"
#include "Src/UI/Result/ResultCommandBar.h"

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @file   ResultScene.h
		 * @brief  リザルトシーン。GameFlow が保持する戦績(撃破数・時間・勝敗)からスコアを出し、
		 *         本家のラウンド集計のように数え上げて見せる。
		 *         数え上げが終わったら、ウイニングライブ(左)かタイトル(右)かを選ばせる。
		 * @author Izumida Kiryu
		 * @date   2026/08/20
		 * @date   2026/11/10: 集計の表示を ResultBoard へ移し、スコアを追加。
		 * @date   2026/11/10: ウイニングライブとタイトルの分岐(ResultCommandBar)を追加。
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
			/**
			 * @brief 分岐のボタンで決まった行き先へシーンを切り替える。
			 * @param enCommand 決まった行き先。
			 */
			void ApplyResultCommand(nsUI::EnResultCommand enCommand);


		private:
			nsUI::ResultBoard stResultBoard_;			//! 集計の表示。
			nsUI::ResultCommandBar stCommandBar_;		//! 数え上げのあとに出す分岐のボタン。
			bool bWon_ = false;							//! セーフルームへ着いたか。ウイニングライブを選べるかに使う。
			bool bIsCommandBarReady_ = false;			//! 分岐のボタンを出したか。
			bool bIsLeaving_ = false;					//! 行き先を決めたか(ライブへのワイプの間に、もう一度決めないように)。
			float fInputGuardTimer_ = 0.0f;				//! 直前入力での即抜けを防ぐ受付猶予タイマー。
		};
	}
}
