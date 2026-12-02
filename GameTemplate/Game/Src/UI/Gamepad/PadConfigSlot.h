#pragma once
#include "Src/UI/Gamepad/GamepadIconPaths.h"
#include "Src/Input/EnAction.h"

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @struct PadConfigSlot
		 * @brief  コントローラー設定の1スロット。
		 * @details 枠内側端 → (anchor.x, 枠Y) → anchor の直角L字。
		 */
		struct PadConfigSlot
		{
			GamepadIconPaths::EnIcon icon;		//! 固定アイコン。
			nsK2EngineLow::EnButton button;		//! このスロットの物理ボタン。
			Vector2 boxCenter;
			Vector2 boxSize;
			Vector2 anchorPos;	//! ボタン中心（線の先端）。
		};

		/*
		 * 本体中心 (0, -20)、表示 460x460。
		 * anchorPos = シルエット上の各ボタン中心（線の先端）。
		 */
		const PadConfigSlot PAD_CONFIG_SLOTS[] =
		{
			/* ----- 左列 ----- */
			{ GamepadIconPaths::EnIcon::View, nsK2EngineLow::enButtonSelect,
				{ -380.0f,  210.0f },{ 320.0f, 48.0f },{ -25.0f,  28.0f } },
			{ GamepadIconPaths::EnIcon::Lt, nsK2EngineLow::enButtonLB2,
				{ -380.0f,  150.0f },{ 320.0f, 48.0f },{ -95.0f,  92.0f } },
			{ GamepadIconPaths::EnIcon::Lb, nsK2EngineLow::enButtonLB1,
				{ -380.0f,   90.0f },{ 320.0f, 48.0f },{ -118.0f,  78.0f } },
			{ GamepadIconPaths::EnIcon::DpadUp, nsK2EngineLow::enButtonUp,
				{ -380.0f,   30.0f },{ 320.0f, 48.0f },{ -48.0f, -12.0f } },
			{ GamepadIconPaths::EnIcon::DpadLeft, nsK2EngineLow::enButtonLeft,
				{ -380.0f,  -30.0f },{ 320.0f, 48.0f },{ -64.0f, -28.0f } },
			{ GamepadIconPaths::EnIcon::DpadRight, nsK2EngineLow::enButtonRight,
				{ -380.0f,  -90.0f },{ 320.0f, 48.0f },{ -32.0f, -28.0f } },
			{ GamepadIconPaths::EnIcon::DpadDown, nsK2EngineLow::enButtonDown,
				{ -380.0f, -150.0f },{ 320.0f, 48.0f },{ -48.0f, -44.0f } },
			{ GamepadIconPaths::EnIcon::StickLPress, nsK2EngineLow::enButtonLB3,
				{ -380.0f, -210.0f },{ 320.0f, 48.0f },{ -85.0f,  38.0f } },

			/* ----- 右列 ----- */
			{ GamepadIconPaths::EnIcon::Menu, nsK2EngineLow::enButtonStart,
				{ 380.0f,  210.0f },{ 320.0f, 48.0f },{ 25.0f,  28.0f } },
			{ GamepadIconPaths::EnIcon::Rt, nsK2EngineLow::enButtonRB2,
				{ 380.0f,  150.0f },{ 320.0f, 48.0f },{ 95.0f,  92.0f } },
			{ GamepadIconPaths::EnIcon::Rb, nsK2EngineLow::enButtonRB1,
				{ 380.0f,   90.0f },{ 320.0f, 48.0f },{ 118.0f,  78.0f } },
			{ GamepadIconPaths::EnIcon::ButtonYColor, nsK2EngineLow::enButtonY,
				{ 380.0f,   30.0f },{ 320.0f, 48.0f },{ 82.0f,  56.0f } },
			{ GamepadIconPaths::EnIcon::ButtonBColor, nsK2EngineLow::enButtonB,
				{ 380.0f,  -30.0f },{ 320.0f, 48.0f },{ 106.0f,  32.0f } },
			{ GamepadIconPaths::EnIcon::ButtonAColor, nsK2EngineLow::enButtonA,
				{ 380.0f,  -90.0f },{ 320.0f, 48.0f },{ 82.0f,   8.0f } },
			{ GamepadIconPaths::EnIcon::ButtonXColor, nsK2EngineLow::enButtonX,
				{ 380.0f, -150.0f },{ 320.0f, 48.0f },{ 58.0f,  32.0f } },
			{ GamepadIconPaths::EnIcon::StickRPress, nsK2EngineLow::enButtonRB3,
				{ 380.0f, -210.0f },{ 320.0f, 48.0f },{ 28.0f, -28.0f } },
		};

		constexpr int PAD_CONFIG_SLOT_COUNT = static_cast<int>(sizeof(PAD_CONFIG_SLOTS) / sizeof(PAD_CONFIG_SLOTS[0])); //! スロット数。
	}
}