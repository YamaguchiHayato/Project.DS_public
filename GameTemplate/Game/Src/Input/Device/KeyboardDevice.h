#pragma once
#include "IInputDevice.h"


namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   KeyboardDevice.h
		 * @brief  キーボードの生押下だけを返す。割り当てやトリガーは持たない。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成
		 */
		class KeyboardDevice : public IInputDevice
		{
		public:
			/* コンストラクタとデストラクタ。*/
			KeyboardDevice() = default;
			virtual ~KeyboardDevice() = default;


		public:
			/**
			 * @brief キーボードの更新処理。
			 */
			void Update() override {};

			/**
			 * @brief 指定した仮想キーが今押されているか。
			 * @param virtualKey VK_XXX、または 'A' などの文字コード。
			 * @return 押されているれば true。0 や無効値は false。
			 */
			bool IsPress(int virtualKey) const;


			/**
			 * @brief 指定した仮想キーが今押されているか(IInputDevice 経由)。
			 * @param code VK_XXX、または 'A' などの文字コード。
			 */
			bool IsPressed(int code) const override
			{
				return IsPress(code);
			}
		};
	}
}