#pragma once
#include "IInputTrigger.h"
#include "Src/Input/Context/ActionMapping.h"
#include <memory>

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   ToggleTrigger.h
		 * @brief  押した瞬間に ON/OFF を反転し、いまの ON を返す判定。
		 * @details オプションで「切り替え」を選んだダッシュ等に使う。
		 *          Update の戻り値は「このフレームのエッジ」ではなく「現在ラッチが ON か」。
		 *          エッジだけ欲しい場合は PressedTrigger を使うこと。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class ToggleTrigger : public IInputTrigger
		{
		public:
			/* コンストラクタとデストラクタ。*/
			ToggleTrigger() = default;
			virtual ~ToggleTrigger() = default;


		public:
			/**
			 * @brief 押した瞬間にラッチを反転し、いまの ON を返す。
			 * @param isPress    いま押されているか。
			 * @param deltaTime 未使用。
			 * @return ラッチが ON なら true。OFF なら false。
			 */
			bool Update(bool isPress, float deltaTime) override;

			/**
			 * @brief エッジ検出用フラグとラッチを両方捨てる。
			 * @details 意図しない「ON のまま」を残さない。
			 */
			void Reset() override;

			/**
			 * @brief Update せずにラッチだけ見る。
			 * @return ON なら true。
			 */
			inline bool IsOn() const 
			{
				return isOn_; 
			}

			/**
			 * @brief ToggleTrigger を生成する。
			 * @param mapping 未使用。表の関数ポインタ型を揃えるための引数。
			 */
			static std::unique_ptr<IInputTrigger> Create(const ActionMapping& /*mapping*/)
			{
				return std::make_unique<ToggleTrigger>();
			}



		private:
			bool wasPress_ = false; //! 前フレームで押されていたか。
			bool isOn_ = false;		//! トグルの現在値。
		};
	}
}