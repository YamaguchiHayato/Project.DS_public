#pragma once
#include <string>
#include <vector>

namespace nsApp
{
	namespace nsItem
	{
		/**
		 * @file   PickupSpawnSetting.h
		 * @brief  物資が出るかもしれない1地点ぶんの設定。配置表(TSV)の1行に当たる。
		 * @details 候補を複数書けるようにしてあり、どれを置くかはニューゲームのたびに抽選する。
		 *          「何を置くか」をデータ側で決められるので、ステージごとに出る銃を変えられる。
		 *          範囲を四角(width / depth)で書き、count を増やせば、1行で区画全体へ撒ける。
		 * @author Izumida Kiryu
		 * @date   2026/10/26
		 * @date   2026/11/26 四角い範囲と、1行から置く数を追加。
		 */
		struct PickupSpawnSetting
		{
			std::vector<std::string> vecCandidates_;	//! 置く候補の名前。この中から1つ抽選する。
			Vector3 vCenter_ = Vector3::Zero;			//! 置く場所の中心。y は床の高さの目安(実際の高さはレイで床に合わせる)。
			float fRadius_ = 0.0f;						//! この半径の円の中へランダムにずらす。0ならその場所ちょうど。
			float fWidth_ = 0.0f;						//! 四角い範囲のX方向の幅。width と depth が両方0より大きいと、円の代わりにこちらを使う。
			float fDepth_ = 0.0f;						//! 四角い範囲のZ方向の奥行き。
			float fChance_ = 1.0f;						//! 1つごとに物資が出る確率(0〜1)。
			int iCount_ = 1;							//! この行から置く数。1つずつ確率と候補を抽選し直す。

			/**
			 * @brief 範囲を四角で書いた行か。
			 * @return width と depth が両方0より大きければ true。
			 */
			inline bool IsRectangle() const
			{
				return fWidth_ > 0.0f && fDepth_ > 0.0f;
			}

			/**
			 * @brief 置く場所をばらつかせる行か。
			 * @return 円か四角の広さがあれば true。ばらつかせない行は、書いた場所ちょうどに置く。
			 */
			inline bool IsScattered() const
			{
				return IsRectangle() || fRadius_ > 0.0f;
			}

			/**
			 * @brief TSVの1行から1地点ぶんの設定を作る。
			 * @param table      読み込んだ表。
			 * @param row        行番号。
			 * @param outSetting 作った設定。
			 * @return 使える行なら true。候補が1つも書かれていない行、半径・幅・奥行きが負の行、置く数が1未満の行は false。
			 */
			static bool Create(const nsK2EngineLow::nsSystem::nsTSVFile::TSVTable& table, int row, PickupSpawnSetting& outSetting);
		};
	}
}
