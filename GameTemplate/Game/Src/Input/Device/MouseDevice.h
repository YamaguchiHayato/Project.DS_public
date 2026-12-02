#pragma once
#include "IInputDevice.h"

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   MouseDevice.h
		 * @brief  エンジンの g_mouse からボタン・ホイール・カーソル位置を読む。
		 * @details カーソルの表示／画面中央固定は CursorLocker の責務。
		 *          視点用の移動量(ピクセル差分)だけ、Locker から SetLookDelta で受け取る。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class MouseDevice : public IInputDevice
		{
		public:
			/* コンストラクタとデストラクタ。*/
			MouseDevice() = default;
			virtual ~MouseDevice() = default;


		public:
			/**
			 * @brief 1フレーム分の更新。
			 * @details ボタンとホイールは g_mouse がエンジン側で更新済み。
			 *          視点Δは毎フレーム一度リセットし、Locker が後から上書きする。
			 */
			void Update() override;

			/**
			 * @brief マウスボタンが押されているか。
			 * @param button 左／右／中。
			 * @return 押されていれば true。g_mouse が無ければ false。
			 */
			bool IsPress(nsK2EngineLow::EnMouseButton button) const;

			/**
			 * @brief ボタンまたはホイールが「いま入力されているか」。
			 * @param code EnMouseButton、または CODE_WHEEL_UP / CODE_WHEEL_DOWN。
			 */
			bool IsPressed(int code) const override;

			/**
			 * @brief マウスボタンをこのフレームで押した瞬間か。
			 * @param button 左／右／中。
			 * @return 押した瞬間なら true。
			 */
			bool IsTrigger(nsK2EngineLow::EnMouseButton button) const;

			/**
			 * @brief このフレームのホイール回転量。
			 * @return ノッチ単位。奥が正、手前が負。未初期化時は 0。
			 */
			int GetWheelDelta() const;

			/**
			 * @brief スプライト空間でのカーソル位置。
			 * @return 中心原点。UI の当たり判定に使う。g_mouse が無ければ Zero。
			 */
			Vector2 GetSpritePos() const;

			/**
			 * @brief 視点旋回用の横移動量(ピクセル)。
			 * @return CursorLocker が入れた値。未設定フレームは 0。
			 */
			inline float GetLookDeltaX() const 
			{
				return lookDeltaX_; 
			}

			/**
			 * @brief 視点旋回用の縦移動量(ピクセル)。
			 * @return CursorLocker が入れた値。未設定フレームは 0。
			 */
		 	inline float GetLookDeltaY() const 
			{
				return lookDeltaY_; 
			}

			/**
			 * @brief 視点用の移動量を受け取る。
			 * @param deltaX 横(右が正)。
			 * @param deltaY 縦(下が正になる座標系を想定)。
			 * @details Update のあとに CursorLocker から呼ぶ。
			 */
			inline void SetLookDelta(float deltaX, float deltaY)
			{
				lookDeltaX_ = deltaX;
				lookDeltaY_ = deltaY;
			}


		public:
			static constexpr int CODE_WHEEL_UP = -1; //! ホイール奥を IsPressed に渡すときのコード。通常の EnMouseButton とぶつからない負値。
			static constexpr int CODE_WHEEL_DOWN = -2; //! ホイール手前を IsPressed に渡すときのコード。


		private:
			float lookDeltaX_ = 0.0f; //! 視点用の横移動量(ピクセル)。
			float lookDeltaY_ = 0.0f; //! 視点用の縦移動量(ピクセル)。
		};
	}
}