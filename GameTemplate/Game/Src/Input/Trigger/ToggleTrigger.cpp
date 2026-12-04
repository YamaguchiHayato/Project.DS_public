#include "stdafx.h"
#include "ToggleTrigger.h"

namespace nsApp
{
	namespace nsInput
	{
		bool ToggleTrigger::Update(bool isPress, float /*deltaTime*/)
		{
			/* 前回は離れていて今回押されたときだけ切替える。*/
			if (isPress && !wasPress_)
				isOn_ = !isOn_;

			/* 次フレームのエッジ判定用。*/
			wasPress_ = isPress;

			/* 呼び出し側には「いま ON か」を返す。*/
			return isOn_;
		}


		void ToggleTrigger::Reset()
		{
			/* 前フレーム押下フラグと ON/OFF 状態を捨てる。*/
			wasPress_ = false;
			isOn_ = false;
		}
	}
}