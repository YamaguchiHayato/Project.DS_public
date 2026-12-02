#pragma once
#include "IInputTrigger.h"
#include "Src/Input/Context/ActionMapping.h"
#include <memory>


namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   DownTrigger.h
		 * @brief  押している間だけ成立する判定。
		 * @details フルオート射撃の「撃っているか」や、キー移動の「今その方向へ進みたいか」に使う。
		 *          内部状態を持たないので、Reset は空実装になる。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class DownTrigger : public IInputTrigger
		{
		public:
			/* コンストラクタとデストラクタ。*/
			DownTrigger() = default;
			virtual ~DownTrigger() = default;


		public:
			/**
			 * @brief 押されていれば true、離れていれば false を返す。
			 * @param isPress    いま押されているか。
			 * @param deltaTime 未使用。インターフェース共通引数。
			 * @return isPress と同じ値。
			 */
			bool Update(bool isPress, float deltaTime) override
			{
				return isPress;
			}

			/**
			 * @brief 状態を持たないため何もしない。
			 */
			void Reset() override {};


			/**
			 * @brief DownTrigger を生成する。
			 * @param mapping 未使用。表の関数ポインタ型を揃えるための引数。
			 */
			static std::unique_ptr<IInputTrigger> Create(const ActionMapping& /*mapping*/)
			{
				return std::make_unique<DownTrigger>();
			}
		};
	}
}