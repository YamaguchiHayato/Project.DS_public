#pragma once
#include "stdint.h"

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @enum  EnAction
		 * @brief ゲーム内の論理操作。デバイス非依存の名前。
		 * @details 旧 InputObserver の EnAction を移したもの。値の意味は変えない。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 * @date   2026/11/25: 列挙を追加。。
		 */
		enum class EnAction : int32_t
		{
			MoveForward,	//! 前進。
			MoveBack, 		//! 後退。
			MoveLeft, 		//! 左移動。
			MoveRight, 		//! 右移動。
			Fire, 			//! 射撃。
			Ads, 			//! エイム。
			NextWeapon, 	//! 次の武器。
			CurrentWeapon, 	//! 現在の武器。
			Reload, 		//! リロード。
			Interact, 		//! インタラクト。
			Light,			//! ライト。
			Pause, 			//! ポーズ。
			Heal,			//! 回復。
			Throw,			//! 投擲。
			QuickItem, 		//! クイックアイテム。
			Sprint, 		//! スプリント。
			Crouch, 		//! しゃがみ。
			Shove,			//! 突き飛ばし。
			MainWeapon,		//! メイン武器。
			SubWeapon,		//! サブ武器。
			Confirm,		//! 決定。
			ViewMode,		//! 視点切り替え。
			StartGame,		//! ゲーム開始。
			OpenDebug,		//! デバッグメニューを開く。
			OpenKeyConfig,	//! キー設定を開く。
			MenuUp,			//! UI: 上へ。
			MenuDown,		//! UI: 下へ。
			MenuLeft,		//! UI: 左へ。
			MenuRight,		//! UI: 右へ。
			MenuCancel,		//! UI: 戻る／キャンセル。
			PrevTab,		//! UI: 前のタブ。
			NextTab,		//! UI: 次のタブ。
			ResetOption,	//! UI: 選択中の項目を初期値に戻す。
			Slide,			//! ヴァルプルギスのスライド。
			JustDodge,		//! ヴァルプルギスのジャスト回避。
			Awakening,		//! ヴァルプルギスの解放。
			DebugGiveValpurgis, //! デバッグ用にヴァルプルギスを付与する。
#ifdef ENABLE_DEBUG_COMMANDS
			DebugReloadValpurgis, //! ヴァルプルギスの設定を再読み込みする。
			DebugToggleMiasma, //! デバッグ用に瘴気のHP減少を切り替える。
#endif
			Count,			//! 操作の数。配列の大きさに使う。
		};
	}
}
