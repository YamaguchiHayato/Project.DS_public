#include "stdafx.h"
#include "system/system.h"
#include "CursorLocker.h"
#include "Src/Input/Device/MouseDevice.h"

namespace
{
	constexpr float NO_DELTA = 0.0f;
	constexpr int CLIENT_ORIGIN = 0;
	constexpr int HALF_DIVISOR = 2;
}

namespace nsApp
{
	namespace nsInput
	{
		CursorLocker::~CursorLocker()
		{
			/* 破棄時にカーソルを消したまま残さない。*/
			ShowCursorIfHidden();
		}


		void CursorLocker::SetLocked(bool enable)
		{
			/* ロック状態を切り替える。*/
			locked_ = enable;

			/* ロックOFFのときはカーソルを表示状態に戻す。*/
			if (!locked_)
				ShowCursorIfHidden();
		}


		void CursorLocker::SetCursorVisible(bool visible)
		{
			/* ロックOFF中でもカーソルを隠す／出す。*/
			if (visible)
				ShowCursorIfHidden();

			/* ロックON中はカーソルを非表示にする。*/
			else if (!cursorHidden_)
			{
				ShowCursor(FALSE);
				cursorHidden_ = true;
			}
		}


		void CursorLocker::Update(MouseDevice& mouse)
		{
			/* ロックOFF、またはウィンドウが取れない／背面なら視点Δは出さない。*/
			/* ロックOFF時は SetCursorVisible の結果を尊重する（毎フレーム表示に戻さない）。*/
			if (!locked_ || g_hWnd == nullptr || GetForegroundWindow() != g_hWnd)
				return;

			/* 初回だけ非表示にする。*/
			if (!cursorHidden_)
			{
				ShowCursor(FALSE);
				cursorHidden_ = true;
			}

			/* クライアント中央のスクリーン座標。*/
			GetClientRect(g_hWnd, &clientRect_);
			center = { (clientRect_.right - clientRect_.left) / HALF_DIVISOR,(clientRect_.bottom - clientRect_.top) / HALF_DIVISOR };

			/* クライアント座標→スクリーン座標に変換。*/
			ClientToScreen(g_hWnd, &center);

			/* 中央からの差分＝視点Δ。*/
			GetCursorPos(&cursor_);
			const float deltaX = static_cast<float>(cursor_.x - center.x);
			const float deltaY = static_cast<float>(cursor_.y - center.y);
			mouse.SetLookDelta(deltaX, deltaY);

			/* 端で止まらないよう中央へ戻す。*/
			SetCursorPos(center.x, center.y);
		}


		void CursorLocker::ShowCursorIfHidden()
		{
			/* 非表示状態でなければ何もしない。*/
			if (!cursorHidden_)
				return;

			/* ShowCursor(TRUE) は呼び出し回数で表示／非表示が切り替わるため、非表示状態のときだけ呼ぶ。*/
			ShowCursor(TRUE);
			cursorHidden_ = false;
		}
	}
}