#pragma once
#include "stdint.h"

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @enum  EnPauseCommand
		 * @brief ポーズメニューで決まった行き先。
		 */
		enum class EnPauseCommand : uint8_t
		{
			None,		//! まだ決まっていない。
			Resume,		//! ゲームに戻る。
			Option,		//! オプションを開く。
			Title,		//! タイトルへ戻る。
		};

		/**
		 * @struct PauseEntry
		 * @brief  ポーズメニュー1行分。
		 */
		struct PauseEntry
		{
			EnPauseCommand command;	//! 選んだときの行き先。
			const wchar_t* label;	//! 表示名。
		};

		/**
		 * @brief ポーズメニューの行き先と表示名の対応表。
		 * @details ここに書いた順番でメニューに並ぶ。
		 */
		inline const PauseEntry PAUSE_ENTRIES[] =
		{
			{ EnPauseCommand::Resume, L"ゲームに戻る" },
			{ EnPauseCommand::Option, L"オプション" },
			{ EnPauseCommand::Title,  L"タイトルへ戻る" },
		};

		/* ポーズ画面の要素数。*/
		inline constexpr int PAUSE_ENTRY_COUNT = static_cast<int>(sizeof(PAUSE_ENTRIES) / sizeof(PAUSE_ENTRIES[0]));
	}
}