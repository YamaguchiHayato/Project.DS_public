#pragma once

#include "PauseEntry.h"
#include "Src/UI/Option/OptionCanvas.h"

namespace nsApp
{
	namespace nsUI
	{
		class OptionUI;

		/**
		 * @file   PauseUI.h
		 * @brief  ポーズメニュー。Option と同じ Canvas 枠で描く。
		 * @author Yamaguchi Hayato
		 */
		class PauseUI : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			PauseUI() = default;
			virtual ~PauseUI();


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;


		public:
			/**
			 * @brief タイトルへ戻るなどが決まったら取り出す。取り出すと未決定に戻る。
			 */
			EnPauseCommand PopCommand();

			/**
			 * @brief オプションが開いていて、Esc でゲームのポーズを切り替えてはいけないとき true。
			 */
			bool IsBlockingPauseToggle() const
			{
				return pOptionUI_ != nullptr;
			}


		private:
			void UpdateKeyboard();
			void UpdateMouse();
			void DecideCurrent();
			bool UpdateOption();
			void OpenOption();


		private:
			OptionCanvas canvas_; //! Option と同じ枠と文字。
			OptionUI* pOptionUI_ = nullptr; //! 開いていなければ nullptr。
			EnPauseCommand pending_ = EnPauseCommand::None; //! シーンへ渡す行き先。
			int cursor_ = 0; //! 選んでいる行。
			bool wasW_ = false; //! W キーが押されていたか。押されていなければカーソルを上げる。
			bool wasS_ = false; //! S キーが押されていたか。押されていなければカーソルを下げる。
			bool wasEnter_ = false; //! Enter キーが押されていたか。押されていなければ決定する。
			bool wasEscape_ = false; //! Escape キーが押されていたか。押されていなければキャンセルする。
			bool visible_ = false; //! ポーズ中だけ描く・入力する。
		};
	}
}