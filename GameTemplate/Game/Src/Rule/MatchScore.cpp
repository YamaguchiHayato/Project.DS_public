#include "stdafx.h"
#include "MatchScore.h"

namespace
{
	const int iScorePerKill_ = 100;			//! 1体倒すごとの点。
	const float fParTime_ = 600.0f;			//! 時間の点が0になる基準時間(秒)。これより早く着いたぶんだけ点が付く。
	const int iTimeBonusPerSecond_ = 10;	//! 基準時間より1秒早いごとの点。最大で 600 x 10 = 6000点。
	const int iClearBonus_ = 5000;			//! セーフルームへ着いたときの点。
}

namespace nsApp
{
	namespace nsRule
	{
		MatchScore CalcMatchScore(int iKillCount, float fClearTime, bool bWon)
		{
			MatchScore stScore;

			/* 撃破数による点。負の値は来ない想定だが、念のため0で止める。*/
			if (iKillCount > 0)
				stScore.iKillScore_ = iKillCount * iScorePerKill_;

			/* クリアしたときだけ、時間の点とクリアの点を付ける。*/
			if (bWon)
			{
				const float fSavedTime = fParTime_ - fClearTime;
				if (fSavedTime > 0.0f)
					stScore.iTimeBonus_ = static_cast<int>(fSavedTime) * iTimeBonusPerSecond_;

				stScore.iClearBonus_ = iClearBonus_;
			}

			/* 合計する。*/
			stScore.iTotalScore_ = stScore.iKillScore_ + stScore.iTimeBonus_ + stScore.iClearBonus_;
			return stScore;
		}
	}
}
