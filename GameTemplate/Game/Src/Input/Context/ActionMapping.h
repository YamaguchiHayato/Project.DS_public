#pragma once
#include "PhysicalBinding.h"
#include "Src/Input/EnAction.h"
#include <vector>

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @enum  EnTriggerKind
		 * @brief Context が覚える Trigger の種類。実体の生成は Mapper 側。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		enum class EnTriggerKind : uint8_t
		{
			Down,		//! 押している間。
			Pressed,	//! 押した瞬間。
			Hold,		//! 長押し。
			Toggle,		//! 押すたびに ON/OFF。
		};

		/**
		 * @struct ActionMapping
		 * @brief  EnAction 1つぶんの割り当てと発火種類。
		 * @details bindings_ のいずれかが押されていれば、そのアクションの生押下は true。
		 *          実際の成立は triggerKind_ に対応する IInputTrigger が決める。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		struct ActionMapping
		{
			EnAction action_ = EnAction::Count; //! 対象の論理操作。
			EnTriggerKind triggerKind_ = EnTriggerKind::Pressed; //! 発火の種類。
			float holdSeconds_ = 0.0f; //! Hold のときだけ使う秒。それ以外は無視。
			std::vector<PhysicalBinding> bindings_; //! 物理入力。OR で評価する。

			/**
			 * @brief 物理入力を1つ足す。
			 * @param binding 足す割り当て。
			 */
			inline void AddBinding(const PhysicalBinding& binding)
			{
				bindings_.push_back(binding);
			}
		};
	}
}