#include "stdafx.h"
#include "KeyboardDevice.h"
#include <windows.h>


namespace nsApp
{
	namespace nsInput
	{
		bool KeyboardDevice::IsPress(int virtualKey) const
		{
			/* キーが押されているか判定する。*/
			if(virtualKey == 0)
				return false;

			/* GetAsyncKeyState は、押されているときに 0x8000() が返る。*/
			return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
		}
	}
}