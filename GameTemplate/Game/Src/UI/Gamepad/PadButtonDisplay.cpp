#include "stdafx.h"
#include "PadButtonDisplay.h"

namespace nsApp
{
	namespace nsUI
	{
		GamepadIconPaths::EnIcon PadButtonDisplay::ToIcon(nsK2EngineLow::EnButton button)
		{
			/* ボタンに対応するアイコンを返す。*/
			switch (button)
			{
			case nsK2EngineLow::enButtonA:		return GamepadIconPaths::EnIcon::ButtonAColor;
			case nsK2EngineLow::enButtonB:		return GamepadIconPaths::EnIcon::ButtonBColor;
			case nsK2EngineLow::enButtonX:		return GamepadIconPaths::EnIcon::ButtonXColor;
			case nsK2EngineLow::enButtonY:		return GamepadIconPaths::EnIcon::ButtonYColor;
			case nsK2EngineLow::enButtonLB1:	return GamepadIconPaths::EnIcon::Lb;
			case nsK2EngineLow::enButtonRB1:	return GamepadIconPaths::EnIcon::Rb;
			case nsK2EngineLow::enButtonLB2:	return GamepadIconPaths::EnIcon::Lt;
			case nsK2EngineLow::enButtonRB2:	return GamepadIconPaths::EnIcon::Rt;
			case nsK2EngineLow::enButtonLB3:	return GamepadIconPaths::EnIcon::StickLPress;
			case nsK2EngineLow::enButtonRB3:	return GamepadIconPaths::EnIcon::StickRPress;
			case nsK2EngineLow::enButtonUp:		return GamepadIconPaths::EnIcon::DpadUp;
			case nsK2EngineLow::enButtonDown:	return GamepadIconPaths::EnIcon::DpadDown;
			case nsK2EngineLow::enButtonLeft:	return GamepadIconPaths::EnIcon::DpadLeft;
			case nsK2EngineLow::enButtonRight:	return GamepadIconPaths::EnIcon::DpadRight;
			case nsK2EngineLow::enButtonStart:	return GamepadIconPaths::EnIcon::Menu;
			case nsK2EngineLow::enButtonSelect:	return GamepadIconPaths::EnIcon::View;
			default:							return GamepadIconPaths::EnIcon::Count;
			}
		}


		const wchar_t* PadButtonDisplay::ToLabel(nsK2EngineLow::EnButton button)
		{
			/* ボタンに対応するラベルを返す。*/
			switch (button)
			{
			case nsK2EngineLow::enButtonA:		return L"A";
			case nsK2EngineLow::enButtonB:		return L"B";
			case nsK2EngineLow::enButtonX:		return L"X";
			case nsK2EngineLow::enButtonY:		return L"Y";
			case nsK2EngineLow::enButtonLB1:	return L"LB";
			case nsK2EngineLow::enButtonRB1:	return L"RB";
			case nsK2EngineLow::enButtonLB2:	return L"LT";
			case nsK2EngineLow::enButtonRB2:	return L"RT";
			case nsK2EngineLow::enButtonLB3:	return L"L3";
			case nsK2EngineLow::enButtonRB3:	return L"R3";
			case nsK2EngineLow::enButtonUp:		return L"Up";
			case nsK2EngineLow::enButtonDown:	return L"Down";
			case nsK2EngineLow::enButtonLeft:	return L"Left";
			case nsK2EngineLow::enButtonRight:	return L"Right";
			case nsK2EngineLow::enButtonStart:	return L"Menu";
			case nsK2EngineLow::enButtonSelect:	return L"View";
			default:							return L"?";
			}
		}


		const wchar_t* PadButtonDisplay::ToActionLabel(nsInput::EnAction action)
		{
			/* 操作に対応する表示名を返す。*/
			switch (action)
			{
			case nsInput::EnAction::Light:			return L"ライト";
			case nsInput::EnAction::Ads:			return L"覗き込み";
			case nsInput::EnAction::QuickItem:		return L"クイックアイテム";
			case nsInput::EnAction::CurrentWeapon:	return L"武器切り替え";
			case nsInput::EnAction::NextWeapon:		return L"武器切り替え";
			case nsInput::EnAction::Heal:			return L"回復";
			case nsInput::EnAction::Sprint:			return L"移動/走る";
			case nsInput::EnAction::Pause:			return L"ポーズ";
			case nsInput::EnAction::Fire:			return L"射撃";
			case nsInput::EnAction::Shove:			return L"突き飛ばす";
			case nsInput::EnAction::Throw:			return L"投げる";
			case nsInput::EnAction::Crouch:			return L"しゃがみ";
			case nsInput::EnAction::Interact:		return L"調べる";
			case nsInput::EnAction::Reload:			return L"リロード";
			case nsInput::EnAction::Slide:			return L"スライド";
			case nsInput::EnAction::JustDodge:		return L"ジャスト回避";
			case nsInput::EnAction::Awakening:		return L"解放";
			default:								return L"なし";
			}
		}
	}
}
