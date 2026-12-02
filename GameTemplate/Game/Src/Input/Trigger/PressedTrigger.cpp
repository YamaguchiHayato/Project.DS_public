#include "stdafx.h"
#include "PressedTrigger.h"

namespace nsApp
{
	namespace nsInput
	{
		bool PressedTrigger::Update(bool isPress, float /*deltaTime*/)
		{
			/* 前回は離れていて今回押されたときだけ true を返す。*/
			const bool fired = isPress && !wasPress_;
			/* 次フレームの比較用に、いまの押下を残す。*/
			wasPress_ = isPress;

			return fired;
		}


		void PressedTrigger::Reset()
		{
			/* 前フレーム押下フラグを捨てる。*/
			wasPress_ = false;
		}
	}
}