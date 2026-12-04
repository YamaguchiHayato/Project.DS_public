#include "stdafx.h"
#include "DeadZoneModifier.h"
#include <cmath>

namespace nsApp
{
	namespace nsInput
	{
		DeadZoneModifier::DeadZoneModifier(float threshold): threshold_(threshold){}


		Vector2 DeadZoneModifier::Apply(const Vector2& value) const
		{
			/* 入力ベクトルの長さを求める。*/
			const float length = sqrtf(value.x * value.x + value.y * value.y);

			/* 遊びの内側、またはほぼゼロなら入力なし。*/
			if (length < threshold_ || length <= MIN_LENGTH)
				return Vector2::Zero;

			/* 再スケールの分母。(FULL_RADIUS - threshold) が潰れていると割り切れない。*/
			const float range = FULL_RADIUS - threshold_;
			if (range <= MIN_RANGE)
				return Vector2::Zero;

			/* 残りを、外側へ再スケールする。*/
			const float scaledLength = (length - threshold_) / range;
			const float invLength = 1.0f / length;

			/* 元のベクトルの方向を保ったまま、長さだけ scaledLength にする。*/
			return Vector2(value.x * invLength * scaledLength,value.y * invLength * scaledLength);
		}
	}
}