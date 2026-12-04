#include "stdafx.h"
#include "SensitivityModifier.h"

namespace nsApp
{
	namespace nsInput
	{
		SensitivityModifier::SensitivityModifier(float scale) : scale_(scale){}


		Vector2 SensitivityModifier::Apply(const Vector2& value) const
		{
			/* 倍率を掛ける。*/
			return Vector2(value.x * scale_, value.y * scale_);
		}
	}
}