#pragma once
#include "Src/UI/Gamepad/GamepadIconPaths.h"
#include "Src/Input/EnAction.h"

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @file    PadButtonDisplay.h
		 * @brief   パッドボタン → 表示用アイコン／短い名前。
		 * @details PadConfigUI から見た目変換だけ切り出す。割当の保存は別。
		 * @author  Yamaguchi Hayato
		 * @date    2026/11/30: 新規作成日。
		 */
		class PadButtonDisplay
		{
		public:
			/**
			 * @brief ボタンに対応するアイコン。未知なら Count。
			 * @param button ボタン。
			 */
			static GamepadIconPaths::EnIcon ToIcon(nsK2EngineLow::EnButton button);

			/**
			 * @brief 枠に出す短い名前（A / RT など）。未知なら L"?"。
			 * @param button ボタン。
			 */
			static const wchar_t* ToLabel(nsK2EngineLow::EnButton button);

			/**
			 * @brief 操作の日本語名。未割当なら L"なし"。
			 */
			static const wchar_t* ToActionLabel(nsInput::EnAction action);
		};
	}
}