#include "stdafx.h"
#include "HoldTrigger.h"

namespace nsApp
{
	namespace nsInput
	{
		HoldTrigger::HoldTrigger(float holdSeconds): holdSeconds_(holdSeconds){}


		bool HoldTrigger::Update(bool isPress, float deltaTime)
		{
			/* 離したら計測を捨てて不成立。途中まで押しても持ち越さない。*/
			if (!isPress)
			{
				elapsed_ = MIN_ELAPSED;
				return false;
			}

			/* 押しているあいだだけ時間を進める。*/
			elapsed_ += deltaTime;

			/* 計測時間が holdSeconds_ 以上になったら成立。*/
			return elapsed_ >= holdSeconds_;
		}


		void HoldTrigger::Reset()
		{
			/* 計測中の長押しを破棄し、最初から数え直せるようにする。*/
			elapsed_ = MIN_ELAPSED;
		}


		std::unique_ptr<IInputTrigger> HoldTrigger::Create(const ActionMapping& mapping)
		{
			/* mapping.holdSeconds_ が 0 以下なら、デフォルト値を使う。*/
			const float holdSeconds = (mapping.holdSeconds_ > 0.0f) ? mapping.holdSeconds_ : DEFAULT_HOLD_SECONDS;
			return std::make_unique<HoldTrigger>(holdSeconds);
		}
	}
}