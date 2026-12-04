#include "stdafx.h"
#include "MouseDevice.h"

namespace
{
	const auto RESET_VALUE = 0.0f;
}


namespace nsApp
{
	namespace nsInput
	{
		void MouseDevice::Update()
		{
			/* エンジンのマウスがまだ無い起動直後などを弾く。*/
			lookDeltaX_ = RESET_VALUE;
			lookDeltaY_ = RESET_VALUE;
		}


		bool MouseDevice::IsPress(nsK2EngineLow::EnMouseButton button) const
		{
			/* エンジンのマウスがまだ無い起動直後などを弾く。*/
			if (g_mouse == nullptr)
				return false;

			/* g_mouse が無い場合は押されていない扱いにする。*/
			return g_mouse->IsPress(button);
		}


		bool MouseDevice::IsPressed(int code) const
		{
			/* ホイールはボタン番号ではなく専用コードで見る。*/
			if (code == CODE_WHEEL_UP)
				return GetWheelDelta() > 0;
			if (code == CODE_WHEEL_DOWN)
				return GetWheelDelta() < 0;

			/* エンジンのマウスがまだ無い起動直後などを弾く。*/
			if (g_mouse == nullptr)
				return false;

			/* g_mouse が無い場合は押されていない扱いにする。*/
			return g_mouse->IsPress(static_cast<nsK2EngineLow::EnMouseButton>(code));
		}


		bool MouseDevice::IsTrigger(nsK2EngineLow::EnMouseButton button) const
		{
			/* エンジンのマウスがまだ無い起動直後などを弾く。*/
			if (g_mouse == nullptr)
				return false;

			/* g_mouse が無い場合は押されていない扱いにする。*/
			return g_mouse->IsTrigger(button);
		}


		int MouseDevice::GetWheelDelta() const
		{
			/* 未初期化時は回転なしとして扱う。*/
			if (g_mouse == nullptr)
				return 0;

			/* g_mouse が無い場合は回転なし扱いにする。*/
			return g_mouse->GetWheelDelta();
		}


		Vector2 MouseDevice::GetSpritePos() const
		{
			/* 未初期化時は原点を返し、UI 側の null 分岐を減らす。*/
			if (g_mouse == nullptr)
				return Vector2::Zero;

			/* g_mouse が無い場合は原点扱いにする。*/
			return g_mouse->GetSpritePos();
		}
	}
}