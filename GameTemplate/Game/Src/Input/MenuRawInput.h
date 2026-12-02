#pragma once

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @union MenuEdge
		 * @brief UIの移動を管轄。
		 * @details オプション画面やメニュー画面などアウトゲームにて用います。
		 */
		struct MenuEdge
		{
			bool up = false;   //! 上。
			bool down = false; //! 下。
			bool enter = false; //! 決定。
			bool cancel = false; //! 戻る。
		};


		/**
		 * @file   MenuRawInput.h
		 * @brief  メニューUI専用の生入力（キーボード／パッド）。
		 * @details ゲームプレイ用 InputMapper とは経路を分ける。
		 *          Pause / Option / PadConfig など画面UIが共通利用する。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/25: 新規作成日。
		 */
		namespace nsMenuRawInput
		{
			//! 左スティックをメニュー方向とみなす閾値（-1〜1）。
			extern const float STICK_MENU_THRESHOLD;

			/**
			 * @brief キーボードが今押されているか。
			 * @param virtualKey VK_XXX または 'A' など。
			 * @return 押下中なら true。
			 */
			bool IsKeyDown(int virtualKey);

			/**
			 * @brief 押した瞬間（エッジ）か。was を今の状態に更新する。
			 * @param now いま押されているか。
			 * @param was 前フレームの押下（入出力）。
			 * @return 離→押のときだけ true。
			 */
			bool IsKeyTrigger(bool now, bool& was);

			/**
			 * @brief 0番パッドのボタンが今押されているか。
			 * @param button エンジンの仮想ボタン。
			 * @return 押下中なら true。未接続なら false。
			 */
			bool IsPadButtonDown(nsK2EngineLow::EnButton button);

			/**
			 * @brief 左スティックをメニューの上下左右に変換する。
			 * @param outUp 上。
			 * @param outDown 下。
			 * @param outLeft 左。
			 * @param outRight 右。
			 * @details 閾値未満はニュートラル。斜めは複数方向が同時に true になり得る。
			 */
			void ReadPadStickMenu(bool& outUp, bool& outDown, bool& outLeft, bool& outRight);

			/**
			 * @brief キー1つの「押した瞬間」。
			 * @param virtualKey VK_XXX または 'A' など。
			 * @param was 前フレーム押下（入出力）。
			 * @return エッジなら true。
			 */
			bool PollKeyEdge(int virtualKey, bool& was);

			/**
			 * @brief キー2つのどちらかが押されていれば「押した瞬間」（例: W と ↑）。
			 * @param virtualKeyA 一方。
			 * @param virtualKeyB もう一方。
			 * @param was 前フレーム押下（入出力）。
			 * @return エッジなら true。
			 */
			bool PollKeyOrEdge(int virtualKeyA, int virtualKeyB, bool& was);

			/**
			 * @brief パッドボタンの「押した瞬間」。
			 * @param button エンジンの仮想ボタン。
			 * @param was 前フレーム押下（入出力）。
			 * @return エッジなら true。
			 */
			bool PollPadEdge(nsK2EngineLow::EnButton button, bool& was);

			/**
			 * @brief パッドボタン or スティック方向の「押した瞬間」。
			 * @param button 十字など。
			 * @param stickDown スティックがその方向か。
			 * @param was 前フレーム押下（入出力）。
			 * @return エッジなら true。
			 */
			bool PollPadOrStickEdge(nsK2EngineLow::EnButton button, bool stickDown, bool& was);

			/**
			 * @brief キー2つのどちらかが今押されているか（種まき用）。
			 */
			bool IsKeyOrDown(int virtualKeyA, int virtualKeyB);

			/**
			 * @brief パッドボタン or スティックが今押されているか（種まき用）。
			 */
			bool IsPadOrStickDown(nsK2EngineLow::EnButton button, bool stickDown);

			/**
			 * @brief 上下・決定・戻るのエッジをまとめて取る。
			 * @param wasKeyUp W/↑ 用。
			 * @param wasKeyDown S/↓ 用。
			 * @param wasKeyEnter Enter 用。
			 * @param wasKeyEsc Esc 用。
			 * @param wasPadUp パッド上用。
			 * @param wasPadDown パッド下用。
			 * @param wasPadA A 用。
			 * @param wasPadB B 用。
			 * @param out 結果（KBとパッドを OR 済み）。
			 * @details スティックは関数内で1回だけ読む。
			 */
			void PollSimpleMenuEdges(bool& wasKeyUp,bool& wasKeyDown,bool& wasKeyEnter,bool& wasKeyEsc,bool& wasPadUp,bool& wasPadDown,bool& wasPadA,bool& wasPadB,MenuEdge& out);


		}
	}
}