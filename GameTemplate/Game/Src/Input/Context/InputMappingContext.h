#pragma once
#include "ActionMapping.h"

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   InputMappingContext.h
		 * @brief  場面ごとのキー／ボタン割り当て表。
		 * @details ゲームプレイ用と UI 用でインスタンスを分ける。
		 *          評価(押されているか・Trigger)は InputMapper が行う。
		 *          ここは表の保持と検索だけに徹する。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class InputMappingContext
		{
		public:
			/* コンストラクタとデストラクタ。*/
			InputMappingContext() = default;
			~InputMappingContext() = default;


		public:
			/**
			 * @brief 割り当てを1件追加または上書きする。
			 * @param mapping 追加する内容。同じ EnAction があれば置き換える。
			 */
			void AddOrReplace(const ActionMapping& mapping);

			/**
			 * @brief 指定アクションの割り当てを探す。
			 * @param action 探す論理操作。
			 * @return 見つかればポインタ。無ければ nullptr。所有は Context 側。
			 */
			const ActionMapping* Find(EnAction action) const;

			/**
			 * @brief 全件を走査するための先頭。
			 */
			const std::vector<ActionMapping>& GetMappings() const { return mappings_; }

			/**
			 * @brief 件数。
			 */
			int GetCount() const { return static_cast<int>(mappings_.size()); }

			/**
			 * @brief 表を空にする。
			 */
			void Clear() { mappings_.clear(); }


		private:
			std::vector<ActionMapping> mappings_; //! この Context の割り当て一覧。
		};


		/**
		 * @brief ゲームプレイ用の既定割り当てを作る。
		 * @details キーボード／マウスとパッドの固定表。コンフィグ化は後工程。
		 * @return 埋めた Context。
		 */
		InputMappingContext CreateGameplayContext();

		/**
		 * @brief ポーズ／メニュー用の既定割り当てを作る。
		 * @return 埋めた Context。
		 */
		InputMappingContext CreateUIContext();
	}
}