#include "stdafx.h"
#include "LocalPlayerController.h"
#include "GraphicsSetting.h"

namespace nsApp
{
	namespace nsActor
	{
		void LocalPlayerController::PollIntent(PlayerIntent& stOut)
		{
			/* 実入力を1フレーム更新する。*/
			stInput_.Update();

			/* グラフィックスの設定クラスを取得する。*/
			nsData::GraphicsSetting& setting = nsData::GraphicsSetting::Get();

			/* 移動・視点・射撃・武器・アイテム・ダッシュ/しゃがみの入力を PlayerIntent に写す。*/
			FillMove(stOut);
			FillLook(stOut, setting);
			FillCombat(stOut);
			FillStance(stOut, setting.GetControl());

			/* ホールド判定。*/
			stOut.bUseHold_ = false;
		}


		void LocalPlayerController::FillMove(PlayerIntent& output)
		{
			/* 移動軸を PlayerInsent(操作キャラの計算ロジックを保持するクラス)に譲渡する。*/
			output.vMoveAxis_ = stInput_.GetMoveAxis();
		}


		void LocalPlayerController::FillLook(PlayerIntent& stOut, nsData::GraphicsSetting& setting)
		{
			/* 視点旋回。感度と上下左右の反転を掛ける。*/
			const float sensitivity = setting.GetSensitivity();
			const float invertX = setting.GetCamera().IsON(nsData::CameraItem::InvertX) ? -1.0f : 1.0f;
			const float invertY = setting.GetCamera().IsON(nsData::CameraItem::InvertY) ? -1.0f : 1.0f;
			stOut.fLookYawDelta_ = stInput_.GetMouseDeltaX() * fLookSensitivity_ * sensitivity * invertX;
			stOut.fLookPitchDelta_ = -stInput_.GetMouseDeltaY() * fLookPitchSensitivity_ * sensitivity * invertY;
		}


		void LocalPlayerController::FillCombat(PlayerIntent& stOut)
		{
			/* 射撃。*/
			stOut.bFirePress_ = stInput_.IsFirePress();
			stOut.bFireTrigger_ = stInput_.IsFireTrigger();
			/* リロード。*/
			stOut.bReloadTrigger_ = stInput_.IsReloadTrigger();
			/* 使用・インタラクト(Eキー)。*/
			stOut.bUseTrigger_ = stInput_.IsInteractTrigger();
			/* 武器切替(ホイール)。*/
			stOut.bWeaponNextTrigger_ = stInput_.IsWeaponSwitchNextTrigger();
			stOut.bWeaponPrevTrigger_ = stInput_.IsWeaponSwitchPrevTrigger();
			/* 数字キーでの直接持ち替え(1=メイン, 2=サブ)。*/
			stOut.bMainWeaponTrigger_ = stInput_.IsMainWeaponTrigger();
			stOut.bSubWeaponTrigger_ = stInput_.IsSubWeaponTrigger();
			/* ライト・ポーズ。*/
			stOut.bLightTrigger_ = stInput_.IsLightTrigger();
			stOut.bPauseTrigger_ = stInput_.IsPauseTrigger();
			/* アイテム(メディキット/投擲/即効アイテム)。*/
			stOut.bHealPress_ = stInput_.IsHealPress();
			stOut.bThrowTrigger_ = stInput_.IsThrowTrigger();
			stOut.bQuickItemTrigger_ = stInput_.IsQuickItemTrigger();
			/* 突き飛ばし(Vキー)。*/
			stOut.bShoveTrigger_ = stInput_.IsShoveTrigger();
		}


		void LocalPlayerController::FillStance(PlayerIntent& stOut, const nsData::ControlSetting& control)
		{
			/* ダッシュ。*/
			ResolveHoldOrToggle(control.IsON(nsData::ControlItem::SprintToggle), stInput_.IsSprintPress(), stInput_.IsSprintTrigger(), bSprintToggleOn_, stOut.bSprintPress_);

			/* しゃがみ。*/
			ResolveHoldOrToggle(control.IsON(nsData::ControlItem::CrouchToggle), stInput_.IsCrouchPress(), stInput_.IsCrouchTrigger(), bCrouchToggleOn_, stOut.bCrouchPress_);

			/* 覗き込みは常に押している間。*/
			stOut.bAdsPress_ = stInput_.IsAdsPress();

			/* 覗き込み開始でダッシュ解除（切り替えダッシュ対策）。*/
			if (stOut.bAdsPress_)
			{
				bSprintToggleOn_ = false;
				stOut.bSprintPress_ = false;
			}

			/* しゃがみ中はダッシュ不可。*/
			if (stOut.bCrouchPress_)
			{
				bSprintToggleOn_ = false;
				stOut.bSprintPress_ = false;
			}
		}



		void LocalPlayerController::ResolveHoldOrToggle(bool toggleMode, bool isPress, bool isTrigger, bool& latch, bool& outPress)
		{
			/* トグルモードかどうかで、押している間だけ有効にするか、押した瞬間に状態を反転させるかを切り替える。*/
			if (toggleMode)
			{
				/* 押した瞬間だけ状態を反転し、次に押すまで維持する。*/
				if (isTrigger)
					latch = !latch;

				/* トグル状態をそのまま返す。*/
				outPress = latch;
			}


			else
			{
				/* 押している間だけ有効。latch は残さない。*/
				latch = false;
				outPress = isPress;
			}
		}
	}
}
