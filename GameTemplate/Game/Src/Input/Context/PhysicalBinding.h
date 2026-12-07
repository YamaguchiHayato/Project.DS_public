#pragma once
#include "stdint.h"

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @enum  EnPhysicalKind
		 * @brief 割り当てに使える物理入力の種類。
		 * @details Device のどれを見るかを表す。軸(スティック／視点Δ)は Mapper が別途合成する。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		enum class EnPhysicalKind : uint8_t
		{
			None,			//! 未設定。
			Keyboard,		//! キーボード仮想キー。code_ は VK / 文字コード。
			MouseButton,	//! マウスボタン。code_ は EnMouseButton。
			MouseWheelUp,	//! ホイール奥。code_ は未使用。
			MouseWheelDown,	//! ホイール手前。code_ は未使用。
			PadButton,		//! パッドボタン。code は EnButton。
			PadChord,		//! パッドの2ボタンを組み合わせる。
		};

		/**
		 * @struct PhysicalBinding
		 * @brief  論理アクションに紐づける物理入力1つ。
		 * @details 1つの EnAction に複数付けて OR する(キーとパッドの両対応)。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		struct PhysicalBinding
		{
			EnPhysicalKind kind = EnPhysicalKind::None; //! 入力の種類。
			int code = 0; //! キー／ボタン番号。種類によって意味が変わる。
			int modifierCode = 0; //! PadChord の補助ボタン。

			/**
			 * @brief キーボード割り当てを作る。
			 * @param virtualKey VK_XXX または 'A' など。
			 */
			static PhysicalBinding Keyboard(int virtualKey)
			{
				PhysicalBinding binding;
				binding.kind = EnPhysicalKind::Keyboard;
				binding.code = virtualKey;
				return binding;
			}

			/**
			 * @brief マウスボタン割り当てを作る。
			 * @param button 左／右／中。
			 */
			static PhysicalBinding MouseButton(nsK2EngineLow::EnMouseButton button)
			{
				PhysicalBinding binding;
				binding.kind = EnPhysicalKind::MouseButton;
				binding.code = static_cast<int>(button);
				return binding;
			}

			/**
			 * @brief ホイール奥。
			 */
			static PhysicalBinding WheelUp()
			{
				PhysicalBinding binding;
				binding.kind = EnPhysicalKind::MouseWheelUp;
				return binding;
			}

			/**
			 * @brief ホイール手前。
			 */
			static PhysicalBinding WheelDown()
			{
				PhysicalBinding binding;
				binding.kind = EnPhysicalKind::MouseWheelDown;
				return binding;
			}

			/**
			 * @brief パッドの2ボタンを組み合わせた割り当てを作る。
			 */
			static PhysicalBinding PadChord(nsK2EngineLow::EnButton modifier, nsK2EngineLow::EnButton button)
			{
				return { EnPhysicalKind::PadChord, static_cast<int>(button), static_cast<int>(modifier) };
			}

			//! パッドの単独ボタン割り当てを作る。
			static PhysicalBinding PadButton(nsK2EngineLow::EnButton button)
			{
				PhysicalBinding binding;
				binding.kind = EnPhysicalKind::PadButton;
				binding.code = static_cast<int>(button);
				return binding;
			}
		};
	}
}