#pragma once

#include "PauseEntry.h"
#include "Src/UI/Option/OptionCanvas.h"
#include "Src/UI/Option/OptionUI.h"
#include "Src/Input/MenuRawInput.h"
#include "Src/Input/InputGuideText.h"


namespace nsApp
{
	class SaundManager;


	namespace nsUI
	{
		/**
		 * @file    PauseUI.h
		 * @brief   ポーズメニュー。Option と同じ Canvas 枠で描く。
		 * @details メニューの論理入力は InputMapper の UI Context を使う。
		 *          Confirm / MenuCancel / MenuUp / MenuDown により、キーボードとパッドを同じ経路で扱う。
		 *          マウスのホバーとクリックだけは従来どおり g_mouse を見る。
		 *          ポーズの「開く」は Player 側の EnAction::Pause。「閉じる」だけがここ（MenuCancel）。
		 * @author  Yamaguchi Hayato
		 * @date    2026/11/25: InputMapper(UI Context) 接続。
		 * @date    2026/11/26: MenuRawInput へ共通化。
		 * @date    2026/12/03: SEを再生するための関数を追加。
		 * @date    2026/12/09: Option を事前生成し OpenOverlay で同フレーム表示。
		 */
		class PauseUI : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			PauseUI() = default;
			virtual ~PauseUI();


		public:
			/**
			 * @brief 初回起動。キャンバスと Option オーバーレイを用意する。
			 * @return 成功なら true。
			 */
			bool Start() override;

			/**
			 * @brief 1フレーム更新。ポーズ中だけメニュー入力を処理する。
			 */
			void Update() override;

			/**
			 * @brief ポーズメニューを描画する。オプション中は描かない。
			 * @param rc 描画コンテキスト。
			 */
			void Render(RenderContext& rc) override;


		public:
			/**
			 * @brief タイトルへ戻るなど、シーンへ渡す行き先を取り出す。
			 * @return 保留中のコマンド。取り出すと None に戻る。
			 */
			EnPauseCommand PopCommand();

			/**
			 * @brief オプションが開いていて、Player 側のポーズ開閉を止めるべきとき true。
			 * @return Option 表示中なら true。
			 */
			bool IsBlockingPauseToggle() const
			{
				return pOptionUI_ != nullptr && pOptionUI_->IsOpen();
			}

			/**
			 * @brief システム系のSEを鳴らす。
			 */
			void PlaySystemSE(int kind);


		private:
			/**
			 * @brief キーボードとパッドで、閉じる・上下・決定を処理する。
			 * @details ポーズ突入直後や Option 閉鎖直後は、was* / consumeMenuCancelOnce_ で誤エッジを防ぐ。
			 */
			void UpdateMenuInput();

			/**
			 * @brief マウスのホイール／ホバー／左クリックで行選択と決定を行う。
			 */
			void UpdateMouse();

			/**
			 * @brief いまのカーソル行を決定する。Resume / Option / Title を振り分ける。
			 */
			void DecideCurrent();

			/**
			 * @brief OptionUI を事前生成し、閉じた待機状態にする。
			 */
			void EnsureOptionOverlay();

			/**
			 * @brief OptionUI が開いていればそちらを優先し、閉じていれば待機に戻す。
			 * @return オプション操作中でポーズメニュー入力を止めるなら true。
			 */
			bool UpdateOption();

			/**
			 * @brief OptionUI をオーバーレイで開く。既に開いていれば種まきだけやり直す。
			 */
			void OpenOption();


		private:
			nsInput::InputGuideText guideText_;	//! 操作ガイド（キー/パッド切替）。
			OptionCanvas canvas_; //! Option と同じ枠と文字。
			OptionUI* pOptionUI_ = nullptr; //! 事前生成。開閉は IsOpen。
			EnPauseCommand pending_ = EnPauseCommand::None; //! シーンへ渡す行き先。
			MenuEdge edges_; //! < KB＋パッドのエッジをまとめて取る。
			int cursor_ = 0; //! 選んでいる行。
			bool visible_ = false; //! 直前フレームでポーズ表示中だったか。突入検出にも使う。
			bool wasEscape_ = false; //! キーボード Esc。
			bool wasW_ = false; //! W キー。
			bool wasS_ = false; //! S キー。
			bool wasEnter_ = false; //! Enter キー。
			bool wasPadUp_ = false; //! 十字上／スティック上。
			bool wasPadDown_ = false; //! 十字下／スティック下。
			bool wasPadA_ = false; //! A（決定）。
			bool wasPadB_ = false; //! B（戻る）。
			bool consumeMenuCancelOnce_ = false; //! 開いた直後／Option 閉鎖直後の MenuCancel を1回捨てる。
			bool consumeMenuUpOnce_ = false; //! 開いた直後の MenuUp 誤エッジを1回捨てる。
			bool consumeMenuDownOnce_ = false; //! 開いた直後の MenuDown 誤エッジを1回捨てる。
			bool consumeConfirmOnce_ = false; //! 開いた直後の Confirm 誤エッジを1回捨てる。
		};
	}
}