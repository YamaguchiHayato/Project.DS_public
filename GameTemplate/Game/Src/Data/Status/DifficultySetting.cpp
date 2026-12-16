#include "stdafx.h"
#include "DifficultySetting.h"


namespace nsApp
{
	namespace nsData
	{
		const DifficultyParam& DifficultySetting::GetParameter() const
		{
			/* 難易度別テーブル（4つ目と特殊効果は仮値、最後に調整）。*/
			static constexpr DifficultyParam TABLE[static_cast<int>(EnDifficulty::enCount)] =
			{
				/* HP,    ATK,   感知,  湧き,  特殊効果 */
				{ 0.75f, 0.75f, 0.85f, 0.80f, enDifficultyEffect_None },
				{ 1.00f, 1.00f, 1.00f, 1.00f, enDifficultyEffect_None },
				{ 1.35f, 1.30f, 1.15f, 1.25f, enDifficultyEffect_Reserved1 },
				{ 1.80f, 1.60f, 1.30f, 1.50f, enDifficultyEffect_Reserved1 | enDifficultyEffect_Reserved2 },	//! 4つ目（仮）
			};

			/* 現在の難易度に対応する行を返す。*/
			return TABLE[static_cast<int>(difficulty_)];
		}
	}
}