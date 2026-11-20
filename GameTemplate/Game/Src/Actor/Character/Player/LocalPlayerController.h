#pragma once
#include "IPlayerController.h"
#include "PlayerInput.h"
#include "GraphicsSetting.h"


namespace nsApp
{
	namespace nsActor
	{
		/**
		 * @file   LocalPlayerController.h
		 * @brief  ローカル実機(キーボード＆マウス)の入力から PlayerIntent を組み立てる
		 *         コントローラ。デバイス依存(感度・キー割当)はすべてここに閉じ込め、
		 *         Player本体にはデバイス非依存の Intent だけを渡す。
		 * @author Izumida Kiryu
		 * @date   2026/08/20: 新規作成日。
		 * @date   2026/11/19: ダッシュ/しゃがみの切り替え判定関数を追加。
		 */
		class LocalPlayerController : public IPlayerController
		{
		public:
			/* コンストラクタとデストラクタ。*/
			LocalPlayerController() = default;
			virtual ~LocalPlayerController() = default;


		public:
			/**
			 * @brief 実入力を1フレーム分ポーリングし、PlayerIntent へ写す。
			 * @param stOut 充填先の PlayerIntent。
			 */
			void PollIntent(PlayerIntent& stOut) override;


		private:
			/**
			 * @brief 移動軸を PlayerInsent(操作キャラの計算ロジックを保持するクラス)に譲渡する。
			 * @param output 譲渡するクラス。
			 */
			void FillMove(PlayerIntent& output);

			/**
			 * @brief 視点移動を PlayerInsent(操作キャラの計算ロジックを保持するクラス)に譲渡する。
			 * @param output 譲渡対象クラス。
			 * @param settings グラフィック設定クラス。感度や上下反転の設定を参照する。
			 */
			void FillLook(PlayerIntent& output, nsData::GraphicsSetting& settings);

			/**
			 * @brief 射撃・武器・アイテムなど、押下／トリガーの単純写し。
			 * @param stOut 充填先。
			 */
			void FillCombat(PlayerIntent& stOut);

			/**
			 * @brief ダッシュ・しゃがみ・覗き込み（押している間／切り替え）。
			 * @param stOut   充填先。
			 * @param control 操作設定。
			 */
			void FillStance(PlayerIntent& stOut, const nsData::ControlSetting& control);

			/**
			 * @brief 押している間／切り替えを1か所で解決する。
			 * @param toggleMode true なら切り替え、false なら押している間。
			 * @param isPress    いま押されているか。
			 * @param isTrigger  このフレームで押した瞬間か。
			 * @param latch      切り替え用の latched 状態（入出力）。
			 * @param outPress   Intent へ出す「今その姿勢でいたいか」。
			 */
			void ResolveHoldOrToggle(bool toggleMode, bool isPress, bool isTrigger, bool& latch, bool& outPress);


		private:
			PlayerInput	stInput_; //! キーボード＆マウスの生入力→論理コマンド。
			float fLookSensitivity_ = 0.002f;		//! マウス横(px)→ヨー(ラジアン)。
			float fLookPitchSensitivity_ = 0.0018f;	//! マウス縦(px)→ピッチ(ラジアン)。
			bool bAdsToggleOn_ = false; //! 覗き込みが「切り替え」のときの状態。
			bool bSprintToggleOn_ = false; //! ダッシュが「切り替え」のときの状態。
			bool bCrouchToggleOn_ = false; //! しゃがみが「切り替え」のときの状態。
		};
	}
}
