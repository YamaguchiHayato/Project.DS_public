#include "stdafx.h"
#include "LocalPlayerController.h"
#include "GraphicsSetting.h"
#include "Src/Input/CursorLocker/InputMapper.h"
#include "Src/System/GamePause.h"

namespace nsApp
{
	namespace nsActor
	{
		void LocalPlayerController::PollIntent(PlayerIntent& stOut, bool bAllowAds, bool bAllowCrouch)
		{
			/* ポーズ状態に合わせて Context / カーソルを切り替える。*/
			SyncPauseContext();

			/* 感度・反転・トグル設定の参照元。*/
			nsData::GraphicsSetting& setting = nsData::GraphicsSetting::Get();

			/* 移動・視点・戦闘・姿勢を Intent へ写す。*/
			FillMove(stOut);
			FillLook(stOut, setting);
			FillCombat(stOut);
			FillStance(stOut, setting.GetControl(), bAllowAds, bAllowCrouch);

			/* 蘇生ホールドは別系統。現状は未接続のため false 固定。*/
			stOut.bUseHold_ = false;
		}


		void LocalPlayerController::SyncPauseContext()
		{
			/* Mapper のインスタンスを取得する。*/
			const bool paused = nsSystem::IsGamePaused();

			/* 変化したフレームだけ切り替える。毎フレーム Rebuild しない。*/
			if (paused == wasPaused_)
				return;

			/* ポーズ解除直後、Esc を離すまで Pause トリガーを無視する。*/
			if (wasPaused_ && !paused)
				ignorePauseUntilEscUp_ = true;

			/* ポーズ状態を記録する。*/
			wasPaused_ = paused;
		}


		void LocalPlayerController::FillMove(PlayerIntent& output)
		{
			/* Mapper の XY(右+/前+) を Intent の XZ へ載せ替える。*/
			const Vector2 axis = Mapper().GetMoveAxis();
			output.vMoveAxis_ = Vector3(axis.x, 0.0f, axis.y);
		}


		void LocalPlayerController::FillLook(PlayerIntent& stOut, nsData::GraphicsSetting& setting)
		{
			/* Mapper 側の軸反転は使わず、従来どおり GraphicsSetting で掛ける。*/
			const Vector2 look = Mapper().GetLookAxis();
			const float sensitivity = setting.GetSensitivity();
			const float invertX = setting.GetCamera().IsON(nsData::CameraItem::InvertX) ? -1.0f : 1.0f;
			const float invertY = setting.GetCamera().IsON(nsData::CameraItem::InvertY) ? -1.0f : 1.0f;

			stOut.fLookYawDelta_ = look.x * fLookSensitivity_ * sensitivity * invertX;
			stOut.fLookPitchDelta_ = -look.y * fLookPitchSensitivity_ * sensitivity * invertY;
		}


		void LocalPlayerController::FillCombat(PlayerIntent& stOut)
		{
			/* Mapper のインスタンスを取得する。*/
			nsInput::InputMapper& mapper = Mapper();

			/* Fire は Context 上 Down。Active=押しっぱなし、エッジは MakeEdge で作る。*/
			const bool firePress = mapper.IsActionActive(nsInput::EnAction::Fire);
			stOut.bFirePress_ = firePress;
			stOut.bFireTrigger_ = MakeEdge(firePress, wasFirePress_);

			/* Ads は押しっぱなし。*/
			stOut.bAdsPress_ = mapper.IsActionActive(nsInput::EnAction::Ads);

			/* 武器切替は新 EnAction 名(NextWeapon / CurrentWeapon)に合わせる。*/
			stOut.bWeaponNextTrigger_ = mapper.IsActionActive(nsInput::EnAction::NextWeapon);
			stOut.bWeaponPrevTrigger_ = mapper.IsActionActive(nsInput::EnAction::CurrentWeapon);

			/* Pressed 系は IsActionActive がそのままエッジ相当。*/
			stOut.bReloadTrigger_ = mapper.IsActionActive(nsInput::EnAction::Reload);
			stOut.bUseTrigger_ = mapper.IsActionActive(nsInput::EnAction::Interact);
			stOut.bUseHeld_ = mapper.IsActionHeld(nsInput::EnAction::Interact);
			stOut.bMainWeaponTrigger_ = mapper.IsActionActive(nsInput::EnAction::MainWeapon);
			stOut.bSubWeaponTrigger_ = mapper.IsActionActive(nsInput::EnAction::SubWeapon);
			stOut.bLightTrigger_ = mapper.IsActionActive(nsInput::EnAction::Light);

			/* Pause は押した瞬間だけ true にする。ポーズ解除直後は Esc を離すまで無視する。*/
			if (ignorePauseUntilEscUp_)
			{
				/* ポーズ解除直後、Esc を離すまで Pause トリガーを無視する。*/
				stOut.bPauseTrigger_ = false;
				if((GetAsyncKeyState(VK_ESCAPE) &0x8000) == 0)
					ignorePauseUntilEscUp_ = false;
			}
			else
				stOut.bPauseTrigger_ = mapper.IsActionActive(nsInput::EnAction::Pause);

			/* Heal は Hold。成立中を押しっぱなしとして渡す。*/
			stOut.bHealPress_ = mapper.IsActionActive(nsInput::EnAction::Heal);
			stOut.bThrowTrigger_ = mapper.IsActionActive(nsInput::EnAction::Throw);
			stOut.bQuickItemTrigger_ = mapper.IsActionActive(nsInput::EnAction::QuickItem);
			stOut.bShoveTrigger_ = mapper.IsActionActive(nsInput::EnAction::Shove);
			stOut.bSlideTrigger_ = mapper.IsActionActive(nsInput::EnAction::Slide);
			stOut.bJustDodgeTrigger_ = mapper.IsActionActive(nsInput::EnAction::JustDodge);
			stOut.bAwakeningTrigger_ = mapper.IsActionActive(nsInput::EnAction::Awakening);
		}


		void LocalPlayerController::FillStance(PlayerIntent& stOut, const nsData::ControlSetting& control, bool bAllowAds, bool bAllowCrouch)
		{
			/* Mapper のインスタンスを取得する。*/
			nsInput::InputMapper& mapper = Mapper();

			/* ダッシュ。Context は Down。トグル時はエッジでラッチを反転する。*/
			const bool sprintPress = mapper.IsActionActive(nsInput::EnAction::Sprint);
			const bool sprintTrigger = MakeEdge(sprintPress, wasSprintPress_);
			ResolveHoldOrToggle(control.IsON(nsData::ControlItem::SprintToggle), sprintPress, sprintTrigger, bSprintToggleOn_, stOut.bSprintPress_);

			/* しゃがみ。同様。*/
			const bool crouchPress = mapper.IsActionActive(nsInput::EnAction::Crouch);
			const bool crouchTrigger = MakeEdge(crouchPress, wasCrouchPress_);
			if (bAllowCrouch)
				ResolveHoldOrToggle(control.IsON(nsData::ControlItem::CrouchToggle), crouchPress, crouchTrigger, bCrouchToggleOn_, stOut.bCrouchPress_);
			else
			{
				bCrouchToggleOn_ = false;
				stOut.bCrouchPress_ = false;
			}

			/* 覗き込みは常に押している間。*/
			stOut.bAdsPress_ = bAllowAds && mapper.IsActionActive(nsInput::EnAction::Ads);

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


		bool LocalPlayerController::MakeEdge(bool isPress, bool& wasPress)
		{
			/* 前回離・今回押のときだけ true。*/
			const bool edge = isPress && !wasPress;
			wasPress = isPress;
			return edge;
		}


		void LocalPlayerController::ResolveHoldOrToggle(bool toggleMode, bool isPress, bool isTrigger, bool& latch, bool& outPress)
		{
			if (toggleMode)
			{
				/* 押した瞬間だけ状態を反転し、次に押すまで維持する。*/
				if (isTrigger)
					latch = !latch;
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
