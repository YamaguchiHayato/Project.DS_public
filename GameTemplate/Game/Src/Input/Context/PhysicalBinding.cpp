#include "stdafx.h"
#include "PhysicalBinding.h"

namespace nsApp
{
	namespace nsInput
	{
		PhysicalBinding PhysicalBinding::PadChord(nsK2EngineLow::EnButton modifier, nsK2EngineLow::EnButton button)
		{
			return { EnPhysicalKind::PadChord, static_cast<int>(button), static_cast<int>(modifier) };
		}
	}
}
