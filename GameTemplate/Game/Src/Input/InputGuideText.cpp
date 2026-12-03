#include "stdafx.h"
#include "InputGuideText.h"
#include "Src/System/AnyKeyInput.h"

namespace nsApp
{
	namespace nsInput
	{
		/* 起動時はキーマウ案内から始める。*/
		EnActiveInputDevice InputGuideText::activeDevice_ = EnActiveInputDevice::KeyboardMouse;


		void InputGuideText::UpdateActiveDevice()
		{
			/* --- キー／マウスが今活動しているか --- */
			const bool keyDown = nsSystem::IsAnyKeyPress();
			const bool mouseButton = (g_mouse != nullptr) && (g_mouse->IsPress(nsK2EngineLow::enMouseButtonLeft) ||
					g_mouse->IsPress(nsK2EngineLow::enMouseButtonRight) ||
					g_mouse->IsPress(nsK2EngineLow::enMouseButtonMiddle) ||
					g_mouse->GetWheelDelta() != 0);
			/* ポーズ中はカーソルが動いただけでもキーマウ扱いにする。*/
			static POINT s_lastCursor = {};
			static bool s_hasLastCursor = false;
			POINT cursorNow = {};
			GetCursorPos(&cursorNow);
			bool mouseMoved = false;

			/* ポーズ中はカーソルが動いただけでもキーマウ扱いにする。*/
			if (s_hasLastCursor && (cursorNow.x != s_lastCursor.x || cursorNow.y != s_lastCursor.y))
				mouseMoved = true;

			s_lastCursor = cursorNow;
			s_hasLastCursor = true;

			/* キーマウが今活動しているか。*/
			const bool kbMouseNow = keyDown || mouseButton || mouseMoved;

			/* --- パッドが今活動しているか --- */
			const bool padButtonNow = (g_pad[0] != nullptr) && g_pad[0]->IsPressAnyKey();

			/*
			 * スティックは長さがしきい値を超えたときだけ活動とみなす。
			 * エンジン側で正規化されるため、デッドゾーン外はほぼ長さ1になる。
			 */
			constexpr float STICK_EDGE = 0.5f;
			bool stickNow = false;
			if (g_pad[0] != nullptr)
			{
				const float lx = g_pad[0]->GetLStickXF();
				const float ly = g_pad[0]->GetLStickYF();
				const float rx = g_pad[0]->GetRStickXF();
				const float ry = g_pad[0]->GetRStickYF();
				stickNow =(lx * lx + ly * ly > STICK_EDGE * STICK_EDGE) || (rx * rx + ry * ry > STICK_EDGE * STICK_EDGE);
			}
			const bool padNow = padButtonNow || stickNow;

			/*
			 * キーマウを優先する。
			 * スティック押しっぱなし中にキーを押しても、案内がパッドのまま残らないようにする。
			 * どちらも無ければ activeDevice_ は更新しない（前回表示を維持）。
			 */
			if (kbMouseNow)
				activeDevice_ = EnActiveInputDevice::KeyboardMouse;
			else if (padNow)
				activeDevice_ = EnActiveInputDevice::Gamepad;
		}


		EnActiveInputDevice InputGuideText::GetActiveDevice()
		{
			return activeDevice_;
		}


		void InputGuideText::SetTexts(const wchar_t* keyboardText, const wchar_t* gamepadText)
		{
			/* 呼び出し側が nullptr を渡しても落ちないようにする。*/
			keyboardText_ = (keyboardText != nullptr) ? keyboardText : L"";
			gamepadText_ = (gamepadText != nullptr) ? gamepadText : L"";
		}


		const wchar_t* InputGuideText::GetText() const
		{
			/* 有効デバイスに対応するほうの文言を返す。*/
			return (activeDevice_ == EnActiveInputDevice::Gamepad) ? gamepadText_ : keyboardText_;
		}
	}
}