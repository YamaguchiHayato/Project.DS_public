#pragma once
#include "Src/Input/EnAction.h"

namespace nsApp
{
	namespace nsInput
	{
		class InputMapper;
		/**
		 * @file   PadConfigStore.h
		 * @brief  パッド割当の TSV 読込／保存。
		 * @details 列は action と button。PadButton だけ書き換える。
		 *          読込は InputMapper 起動時、保存は付け替え成功時。
		 * @author Yamaguchi Hayato
		 * @date   2026/12/01: 新規作成日。
		 */
		class PadConfigStore
		{
		public:
			/**
			 * @brief padConfig.tsv を読み、指定 Mapper のパッド割当へ反映する。
			 * @param mapper 反映先（コンストラクタ中は *this を渡す）。
			 * @return 読めて反映できれば true。無い／失敗なら false。
			 */
			static bool Load(InputMapper& mapper);

			/**
			 * @brief いまのパッド割当を padConfig.tsv に書く。
			 * @return 書けたら true。
			 */
			static bool Save();

			/**
			 * @brief パッド割当を既定に戻し、TSV も書き直す。
			 * @param mapper 反映先。
			 */
			static bool Reset(InputMapper& mapper);
		};
	}
}