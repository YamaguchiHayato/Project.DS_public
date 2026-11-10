#pragma once

namespace nsApp
{
	namespace nsRule
	{
		/**
		 * @file   MatchScore.h
		 * @brief  試合の戦績(撃破数・かかった時間・勝敗)からスコアを計算する。
		 * @author Izumida Kiryu
		 * @date   2026/11/10
		 * @note   ResolveGameWinner との違い:
		 *         ResolveGameWinner は試合中に勝敗を決める係。こちらは決着したあとの戦績を点数へ換算するだけで、
		 *         状態もゲームオブジェクトも持たない。
		 */

		/**
		 * @struct MatchScore
		 * @brief  スコアの内訳。リザルト画面で項目ごとに見せるため、合計だけでなく内訳も持つ。
		 */
		struct MatchScore
		{
			int iKillScore_ = 0;	//! 撃破数による点。
			int iTimeBonus_ = 0;	//! 早く着いたほど増える点。クリアしたときだけ付く。
			int iClearBonus_ = 0;	//! セーフルームへ着いたときの点。
			int iTotalScore_ = 0;	//! 合計。
		};


		/**
		 * @brief 戦績からスコアを計算する。
		 * @details 撃破数 x 1体あたりの点 + (クリア時のみ)基準時間より早かったぶんの点 + クリアの点。
		 *          敗北時に時間の点を付けないのは、逃げ回って時間を稼ぐと点が増える逆転を防ぐため。
		 * @param iKillCount 撃破数。
		 * @param fClearTime かかった時間(秒)。
		 * @param bWon セーフルームへ着いたら true。
		 * @return スコアの内訳。
		 */
		MatchScore CalcMatchScore(int iKillCount, float fClearTime, bool bWon);
	}
}
