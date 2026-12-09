#pragma once

#include "OptionCanvas.h"
#include "OptionEntry.h"
#include "OptionFooter.h"
#include "OptionModel.h"
#include "OptionRowList.h"
#include "OptionTabBar.h"

namespace nsApp
{
	namespace nsUI
	{
		class KeyConfigUI;
		class PadConfigUI;

		/**
		 * @file   OptionUI.h
		 * @brief  設定画面の司令塔。入力を受け、部品に描画を任せる。
		 * @details 上下・決定・戻るは MenuRawInput::PollSimpleMenuEdges（Pause / Title と同じ経路）。
		 *          左右・タブ・Reset は別 was でエッジ検出。マウスは従来どおり g_mouse。
		 *          開放直後や KeyConfig 閉鎖直後は、Cancel の誤エッジを consumeMenuCancelOnce_ で1回捨てる。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/04: 参考にしたゲームのレイアウトに沿ってタブと行に組み替えた。
		 * @date   2026/11/25: キーボード生キー＋パッド入力へ整理。
		 * @date   2026/11/26: パッド入力判定/関数を追加。
		 * @date   2026/12/09: PollSimpleMenuEdges へ統一。FillRows を描画から外す。サブ UI 中も was 追従。
		 * @date   2026/12/09: Title/Menu 用オーバーレイ Open/Close。開いている間は立ち絵を隠す。
		 */
		class OptionUI : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			OptionUI() = default;
			virtual ~OptionUI();


		public:
			/**
			 * @brief 初回起動。キャンバス準備。オーバーレイ待機なら入力は始めない。
			 * @return 成功なら true。
			 */
			bool Start() override;

			/**
			 * @brief 1フレーム更新。閉じていれば何もしない。開いていれば立ち絵を隠し続ける。
			 */
			void Update() override;

			/**
			 * @brief 設定画面を描画する。閉じている／KeyConfig 中は描かない。
			 * @param rc 描画コンテキスト。
			 */
			void Render(RenderContext& rc) override;


		public:
			/**
			 * @brief 設定画面を閉じるかどうかを返す。
			 * @return 閉じるなら true。
			 */
			bool IsClose() const
			{
				return close_;
			}

			/**
			 * @brief オーバーレイとして表示中か。
			 * @return 開いていれば true。
			 */
			inline bool IsOpen() const
			{
				return bIsOpen_;
			}

			/**
			 * @brief Title/Menu 用に、閉じた状態で事前生成する（Start 後に呼ぶ）。
			 * @details NewGO 直後の Pause 経路では呼ばない（最初から開いたまま）。
			 */
			void PrepareAsOverlay();

			/**
			 * @brief オーバーレイを開く。was を種まきし、立ち絵を隠す。
			 */
			void OpenOverlay();

			/**
			 * @brief オーバーレイを閉じる（破棄はしない。再利用する）。
			 */
			void CloseOverlay();

			/**
			 * @brief システム系のSEを鳴らす。
			 * @param kind SEの種類。SoundKind.h の enSoundKind_ で指定する。
			 */
			void PlaySystemSE(int kind);


		private:
			static constexpr int MAX_TAB_ROWS = 32; //! 1つのタブに並べられる行の上限。


		private:
			/**
			 * @brief 今のタブの行を表から集める。
			 */
			void FillRows();

			/**
			 * @brief カーソルとスクロール位置を、行の数に収める。
			 */
			void ClampCursor();

			/**
			 * @brief タブを切り替える。カーソルは先頭へ戻す。
			 * @param tab 切り替え先。
			 */
			void ChangeTab(OptionTab tab);

			/**
			 * @brief 今の行の値を1刻み動かす。
			 * @param direction 右なら正、左なら負。
			 */
			void StepCurrent(int direction);

			/**
			 * @brief キー設定画面を開く。既に開いていれば何もしない。
			 */
			void OpenKeyConfig();

			/**
			 * @brief キー設定が開いているあいだの後始末。
			 * @return キー設定操作中なら true（本体のメニュー入力は止める）。
			 */
			bool UpdateKeyConfig();

			/**
			 * @brief キーボードとパッドで、戻る・タブ・行・値変更・決定を処理する。
			 * @details 上下・決定・戻るは PollSimpleMenuEdges。開放直後の種まきは Start で行う。
			 * @param bApplyActions false なら was 更新のみ（KeyConfig / PadConfig 中）。
			 */
			void UpdateMenuInput(bool bApplyActions = true);

			/**
			 * @brief マウスのホイール／クリックでタブ・行・値を操作する。
			 */
			void UpdateMouse();

			/**
			 * @brief コントローラー設定を開く。既に開いていれば何もしない。
			 */
			void OpenPadConfig();

			/**
			 * @brief コントローラー設定が開いているあいだの後始末。
			 * @return 操作中なら true（本体のメニュー入力は止める）。
			 */
			bool UpdatePadConfig();

			/**
			 * @brief 今押されているキー／パッドを was に写す（開放フレームの誤決定防止）。
			 */
			void SeedWasFromCurrent();

			/**
			 * @brief タイトル立ち絵を非表示にする。
			 */
			void HideTitleStage();


		private:
			OptionCanvas canvas_; //! 枠と文字。
			OptionTabBar tabBar_; //! 上のタブ。
			OptionRowList rowList_; //! 項目の行。
			OptionFooter footer_; //! 説明と操作ガイド。
			OptionModel model_; //! 値の読み書き。
			const OptionEntry* rows_[MAX_TAB_ROWS] = {}; //! 今のタブの行。
			PadConfigUI* pPadConfig_ = nullptr; //! 開いていなければ nullptr。
			KeyConfigUI* pKeyConfig_ = nullptr; //! キー設定。開いていなければ nullptr。
			OptionTab tab_ = OptionTab::Camera; //! 今のタブ。
			int rowCount_ = 0; //! 今のタブの行数。
			int cursor_ = 0; //! 選んでいる行。
			int top_ = 0; //! 一番上に見せている行。
			bool close_ = false; //! 設定画面を閉じるか。
			bool bIsOpen_ = true; //! 表示・入力するか。Title 事前生成時は PrepareAsOverlay で false。

			/* --- キーボード前フレーム押下（エッジ検出用）--- */
			bool wasEscape_ = false; //! ESC キー。戻る。
			bool wasW_ = false; //! 十字上 or スティック上。
			bool wasS_ = false; //! 十字下 or スティック下。
			bool wasA_ = false; //! 十字左 or スティック左。
			bool wasD_ = false; // 十字右 or スティック右。
			bool wasQ_ = false; //! 前のタブ。
			bool wasE_ = false; //! 次のタブ。
			bool wasR_ = false; //! 選択中の初期化。
			bool wasEnter_ = false; //! 決定。

			/* --- パッド前フレーム押下（エッジ検出用）--- */
			bool wasPadUp_ = false;		//! 十字上 or スティック上。
			bool wasPadDown_ = false;	//! 十字下 or スティック下。
			bool wasPadLeft_ = false;	//! 十字左 or スティック左。
			bool wasPadRight_ = false;	//! 十字右 or スティック右。
			bool wasPadA_ = false;		//! 決定。
			bool wasPadB_ = false;		//! 戻る。
			bool wasPadLB_ = false;		//! 前のタブ。
			bool wasPadRB_ = false;		//! 次のタブ。
			bool wasPadY_ = false;		//! 選択中の初期化。

			float holdStepTimer_ = 0.0f; //! 左右押しっぱなしのリピート用。
			int holdStepDir_ = 0; //! 押し中の方向。-1 / 0 / +1。
			float holdCursorTimer_ = 0.0f; //! 上下押しっぱなしのリピート用。
			int holdCursorDir_ = 0; //! 上下押し中の方向。-1 / 0 / +1。

			bool consumeMenuCancelOnce_ = false; //! キーコンフィグ画面とオプション画面を同時に動じないためのフラグ。
		};
	}
}