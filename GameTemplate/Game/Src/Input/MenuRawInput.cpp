#include "stdafx.h"
#include "MenuRawInput.h"

namespace nsApp
{
	namespace nsUI
	{
		namespace nsMenuRawInput
		{
			/* メニュー用スティックの入り判定。*/
			const float STICK_MENU_THRESHOLD = 0.5f;


			bool IsKeyDown(int virtualKey)
			{
				/* 最上位ビットが立っていれば押下中。*/
				return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
			}


			bool IsKeyTrigger(bool now, bool& was)
			{
				/* 前フレームは離、今フレームは押、のときだけエッジ。*/
				const bool edge = now && !was;
				was = now;
				return edge;
			}

			bool IsPadButtonDown(nsK2EngineLow::EnButton button)
			{
				/* 未接続は押されていない扱い。*/
				if (g_pad[0] == nullptr)
					return false;

				/* パッドのボタン状態を返す。*/
				return g_pad[0]->IsPress(button);
			}


			void ReadPadStickMenu(bool& outUp, bool& outDown, bool& outLeft, bool& outRight)
			{
				/* 毎回クリアしてから読む。途中 return でも呼び出し側がゴミを見ない。*/
				outUp = false;
				outDown = false;
				outLeft = false;
				outRight = false;

				/* パッドが無いときは押されていない扱い。*/
				if (g_pad[0] == nullptr)
					return;

				/* 左スティックの上下左右をメニュー上下左右として扱う。上が正、下が負。左が負、右が正。*/
				const float stickX = g_pad[0]->GetLStickXF();
				const float stickY = g_pad[0]->GetLStickYF();

				/* 上下（上が正、下が負）。*/
				if (stickY > STICK_MENU_THRESHOLD)
					outUp = true;
				else if (stickY < -STICK_MENU_THRESHOLD)
					outDown = true;

				/* 左右（左が負、右が正）。*/
				if (stickX < -STICK_MENU_THRESHOLD)
					outLeft = true;
				else if (stickX > STICK_MENU_THRESHOLD)
					outRight = true;
			}


			bool PollKeyEdge(int virtualKey, bool& was)
			{
				/* 押下中かどうかを調べ、前フレームの押下状態を更新する。*/
				return IsKeyTrigger(IsKeyDown(virtualKey), was);
			}


			bool PollKeyOrEdge(int virtualKeyA, int virtualKeyB, bool& was)
			{
				/* どちらかが押下中かどうかを調べ、前フレームの押下状態を更新する。*/
				return IsKeyTrigger(IsKeyOrDown(virtualKeyA, virtualKeyB), was);
			}


			bool PollPadEdge(nsK2EngineLow::EnButton button, bool& was)
			{
				/* 押下中かどうかを調べ、前フレームの押下状態を更新する。*/
				return IsKeyTrigger(IsPadButtonDown(button), was);
			}


			bool PollPadOrStickEdge(nsK2EngineLow::EnButton button, bool stickDown, bool& was)
			{
				/* 押下中かどうかを調べ、前フレームの押下状態を更新する。*/
				return IsKeyTrigger(IsPadOrStickDown(button, stickDown), was);
			}


			bool IsKeyOrDown(int virtualKeyA, int virtualKeyB)
			{
				/* どちらかが押下中かどうかを返す。*/
				return IsKeyDown(virtualKeyA) || IsKeyDown(virtualKeyB);
			}


			bool IsPadOrStickDown(nsK2EngineLow::EnButton button, bool stickDown)
			{
				/* どちらかが押下中かどうかを返す。*/
				return IsPadButtonDown(button) || stickDown;
			}


			void PollSimpleMenuEdges(bool& wasKeyUp, bool& wasKeyDown, bool& wasKeyEnter, bool& wasKeyEsc, bool& wasPadUp, bool& wasPadDown, bool& wasPadA, bool& wasPadB, MenuEdge& out)
			{
				/* 毎回クリアしてから書く。*/
				out.up = false;
				out.down = false;
				out.enter = false;
				out.cancel = false;

				/* キーボード。*/
				const bool keyUp = PollKeyOrEdge('W', VK_UP, wasKeyUp);
				const bool keyDown = PollKeyOrEdge('S', VK_DOWN, wasKeyDown);
				const bool keyEnter = PollKeyEdge(VK_RETURN, wasKeyEnter);
				const bool keyEsc = PollKeyEdge(VK_ESCAPE, wasKeyEsc);

				/* パッド＋スティック。*/
				bool stickUp = false;
				bool stickDown = false;
				bool stickLeft = false;
				bool stickRight = false;
				ReadPadStickMenu(stickUp, stickDown, stickLeft, stickRight);

				/* パッドの上下左右をメニュー上下左右として扱う。上が正、下が負。左が負、右が正。*/
				const bool padUp = PollPadOrStickEdge(nsK2EngineLow::enButtonUp, stickUp, wasPadUp);
				const bool padDown = PollPadOrStickEdge(nsK2EngineLow::enButtonDown, stickDown, wasPadDown);
				const bool padConfirm = PollPadEdge(nsK2EngineLow::enButtonA, wasPadA);
				const bool padCancel = PollPadEdge(nsK2EngineLow::enButtonB, wasPadB);

				/* キーボード とパッドをまとめる。*/
				out.up = keyUp || padUp;
				out.down = keyDown || padDown;
				out.enter = keyEnter || padConfirm;
				out.cancel = keyEsc || padCancel;
			}
		}
	}
}
