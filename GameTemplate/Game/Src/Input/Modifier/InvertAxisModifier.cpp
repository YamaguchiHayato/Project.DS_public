#include "stdafx.h"
#include "InvertAxisModifier.h"

namespace nsApp
{
	namespace nsInput
	{
		InvertAxisModifier::InvertAxisModifier(bool invertX, bool invertY): invertX_(invertX), invertY_(invertY){}


		Vector2 InvertAxisModifier::Apply(const Vector2& value) const
		{
			/* 軸ごとに符号を選び、成分へ掛ける。*/
			const float signX = invertX_ ? INVERT_SIGN : NORMAL_SIGN;
			const float signY = invertY_ ? INVERT_SIGN : NORMAL_SIGN;

			/* 符号を掛けた値を返す。*/
			return Vector2(value.x * signX, value.y * signY);
		}
	}
}