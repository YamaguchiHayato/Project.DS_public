#pragma once
#include "stdint.h"

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @enum  EnActiveInputDevice
		 * @brief 案内表示の基準にする、最後に活動した入力デバイス。
		 */
		enum class EnActiveInputDevice : uint8_t
		{
			KeyboardMouse,	//! キーボード／マウス。
			Gamepad,		//! ゲームパッド。
		};

		/**
		 * @file   InputGuideText.h
		 * @brief  キーマウ／パッド向け案内文言の保持と解決。
		 * @details 有効デバイスの判定は static で共有する。
		 *          各 UI は SetTexts で文言を渡し、GetText で今の表示を取るだけにする。
		 * @author Yamaguchi Hayato
		 */
		class InputGuideText
		{
		public:
			InputGuideText() = default;

			/**
			 * @brief 生入力から有効デバイスを更新する。
			 * @details InputMapper::Update のデバイス更新後に、毎フレーム1回だけ呼ぶ。
			 *          押しっぱなしではなく、離→入のエッジで切り替える。
			 */
			static void UpdateActiveDevice();

			/**
			 * @brief いま案内の基準になっているデバイスを返す。
			 */
			static EnActiveInputDevice GetActiveDevice();

			/**
			 * @brief キー用・パッド用の文言をセットする。
			 * @param keyboardText キー／マウス向け。nullptr なら空文字。
			 * @param gamepadText パッド向け。nullptr なら空文字。
			 */
			void SetTexts(const wchar_t* keyboardText, const wchar_t* gamepadText);

			/**
			 * @brief いまの有効デバイスに応じた文言を返す。
			 */
			const wchar_t* GetText() const;


		private:
			const wchar_t* keyboardText_ = L""; //! キー／マウス向け文言。
			const wchar_t* gamepadText_ = L""; //! パッド向け文言。
			static EnActiveInputDevice activeDevice_; //! 共有の有効デバイス。
			static bool wasKeyboardMouseActive_; //! 前フレームにキー／マウスが活動していたか。
			static bool wasGamepadActive_; //! 前フレームにパッドが活動していたか。
		};
	}
}