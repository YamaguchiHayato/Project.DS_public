#pragma once
#include "IPlayerController.h"
#include "GraphicsSetting.h"
#include "Src/Input/CursorLocker/InputMapper.h"

namespace nsApp
{
	namespace nsActor
	{
		/**
		 * @file   LocalPlayerController.h
		 * @brief  ローカル実機入力から PlayerIntent を組み立てるコントローラ。
		 * @details デバイス依存は InputMapper 側。ここは Intent への写しと、設定に応じたホールド／トグル解決だけを行う。
		 * @author Izumida Kiryu
		 * @date   2026/08/20: 新規作成日。
		 * @date   2026/11/24: PlayerInput から InputMapper 接続へ変更。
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
			 * @param bAllowAds 覗き込み入力を受け付けるか。
			 * @param bAllowCrouch しゃがみ入力を受け付けるか。
			 */
			void PollIntent(PlayerIntent& stOut, bool bAllowAds, bool bAllowCrouch) override;


		private:
			/**
			 * @brief ポーズ状態の変化に合わせて Mapper の Context とカーソルロックを切り替える。
			 */
			void SyncPauseContext();

			/**
			 * @brief 移動軸を Intent に写す。
			 * @param output 充填先。
			 */
			void FillMove(PlayerIntent& output);

			/**
			 * @brief 視点移動を Intent に写す。感度と軸反転は GraphicsSetting を参照する。
			 * @param output 充填先。
			 * @param settings グラフィック設定。
			 */
			void FillLook(PlayerIntent& output, nsData::GraphicsSetting& settings);

			/**
			 * @brief 射撃・武器・アイテムなど、押下／トリガーを Intent に写す。
			 * @param stOut 充填先。
			 */
			void FillCombat(PlayerIntent& stOut);

			/**
			 * @brief ダッシュ・しゃがみ・覗き込みを Intent に写す。
			 * @param stOut 充填先。
			 * @param control 操作設定（トグル／ホールド）。
			 * @param bAllowAds 覗き込み入力を反映するか。
			 * @param bAllowCrouch しゃがみ入力を反映するか。
			 */
			void FillStance(PlayerIntent& stOut, const nsData::ControlSetting& control, bool bAllowAds, bool bAllowCrouch);

			/**
			 * @brief 押している間／切り替えを1か所で解決する。
			 * @param toggleMode true なら切り替え、false なら押している間。
			 * @param isPress いま押されているか。
			 * @param isTrigger このフレームで押した瞬間か。
			 * @param latch 切り替え用の latched 状態（入出力）。
			 * @param outPress Intent へ出す「今その姿勢でいたいか」。
			 */
			void ResolveHoldOrToggle(bool toggleMode, bool isPress, bool isTrigger, bool& latch, bool& outPress);

			/**
			 * @brief Down 系アクションの押しっぱなしから、押した瞬間だけ true を作る。
			 * @param isPress いま押されているか。
			 * @param wasPress 前フレームの押下（入出力）。
			 * @return 離→押のエッジなら true。
			 */
			bool MakeEdge(bool isPress, bool& wasPress);

			/**
			 * @brief InputMapper のインスタンスを取得する。
			 * @return InputMapper のインスタンス。
			 */
			inline nsInput::InputMapper& Mapper()
			{
				return nsInput::InputMapper::GetInputManager(); 
			}


		private:
			float fLookSensitivity_ = 0.002f; //! マウス横(px)→ヨー(ラジアン)。
			float fLookPitchSensitivity_ = 0.0018f; //! マウス縦(px)→ピッチ(ラジアン)。
			bool bAdsToggleOn_ = false; //! 覗き込みが「切り替え」のときの状態（現状は未使用だが将来用に残す）。
			bool bSprintToggleOn_ = false; //! ダッシュが「切り替え」のときの状態。
			bool bCrouchToggleOn_ = false; //! しゃがみが「切り替え」のときの状態。
			bool wasPaused_ = false; //! 直前フレームがポーズ中だったか。Context 切替の差分検出用。
			bool wasFirePress_ = false; //! 射撃の前フレーム押下。エッジ検出用。
			bool wasSprintPress_ = false; //! ダッシュの前フレーム押下。エッジ検出用。
			bool wasCrouchPress_ = false; //! しゃがみの前フレーム押下。エッジ検出用。
			bool ignorePauseUntilEscUp_ = false; //! ポーズ解除直後、Esc を離すまで Pause トリガーを無視する。
		};
	}
}
