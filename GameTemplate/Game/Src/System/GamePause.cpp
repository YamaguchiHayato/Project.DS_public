#include "stdafx.h"
#include "GamePause.h"

namespace nsApp
{
	namespace nsSystem
	{
		namespace
		{
			bool s_bPaused = false;	//! 現在ポーズ中か。
			bool s_bCinematicActive = false;
		}

		bool IsGamePaused()
		{
			return s_bPaused || s_bCinematicActive;
		}

		bool IsCinematicActive()
		{
			return s_bCinematicActive;
		}

		void SetCinematicActive(bool bActive)
		{
			s_bCinematicActive = bActive;
		}

		void SetGamePaused(bool bPaused)
		{
			s_bPaused = bPaused;
		}

		void ToggleGamePaused()
		{
			s_bPaused = !s_bPaused;
		}
	}
}
