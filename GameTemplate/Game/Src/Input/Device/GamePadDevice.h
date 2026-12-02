#pragma once
#include "IInputDevice.h"

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   GamePadDevice.h
		 * @brief  エンジンの g_pad[0] からボタンとスティック値を読む。
		 * @details デッドゾーンの再処理や感度は Modifier の仕事。
		 *          ここではエンジンが正規化したスティック値をキャッシュするだけにする。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class GamePadDevice : public IInputDevice
		{
		public:
			/* コンストラクタとデストラクタ。*/
			GamePadDevice() = default;
			virtual ~GamePadDevice() = default;


		public:
			/**
			 * @brief 1フレーム分のスティック値を取り込む。
			 * @details g_pad[0] が無ければ未接続扱いし、軸はすべて 0 にする。
			 */
			void Update() override;

			/**
			 * @brief パッドボタンが押されているか。
			 * @param button エンジンの仮想ボタン。
			 * @return 押されていれば true。未接続なら false。
			 */
			bool IsPress(nsK2EngineLow::EnButton button) const;

			/**
			 * @brief パッドボタンが押されているか(IInputDevice 経由)。
			 * @param code EnButton を int にしたもの。
			 */
			bool IsPressed(int code) const override
			{
				return IsPress(static_cast<nsK2EngineLow::EnButton>(code));
			}

			/**
			 * @brief パッドボタンをこのフレームで押した瞬間か。
			 * @param button エンジンの仮想ボタン。
			 * @return 押した瞬間なら true。未接続なら false。
			 */
			bool IsTrigger(nsK2EngineLow::EnButton button) const;

			/**
			 * @brief 左スティック X(-1〜1)。右が正。
			 */
			inline float GetLeftStickX() const
			{
				return leftStickX_; 
			}

			/**
			 * @brief 左スティック Y(-1〜1)。上が正(エンジンの正規化に従う)。
			 */
			inline float GetLeftStickY() const 
			{
				return leftStickY_; 
			}

			/**
			 * @brief 右スティック X(-1〜1)。視点の左右に使う。
			 */
			inline float GetRightStickX() const 
			{
				return rightStickX_; 
			}

			/**
			 * @brief 右スティック Y(-1〜1)。視点の上下に使う。
			 */
			inline float GetRightStickY() const 
			{
				return rightStickY_; 
			}

			/**
			 * @brief 0番パッドを読めているか。
			 * @return ポインタが取れて更新できていれば true。
			 */
			inline bool IsConnected() const 
			{
				return connected_; 
			}


		private:
			bool connected_ = false; //! 0番パッドをこのフレームで使えたか。
			float leftStickX_ = 0.0f; //! 左スティック X。
			float leftStickY_ = 0.0f; //! 左スティック Y。
			float rightStickX_ = 0.0f; //! 右スティック X。
			float rightStickY_ = 0.0f; //! 右スティック Y。
		};
	}
}