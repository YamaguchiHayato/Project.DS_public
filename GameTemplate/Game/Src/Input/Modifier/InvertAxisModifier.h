#pragma once
#include "IInputModifier.h"

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   InvertAxisModifier.h
		 * @brief  軸ごとの符号を反転する。
		 * @details カメラの「左右反転」「上下反転」オプションに対応する。
		 *          true の軸にだけ -1 を掛ける。両方 false なら入力をそのまま返す。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class InvertAxisModifier : public IInputModifier
		{
		public:
			/**
			 * @brief コンストラクタ。
			 * @param invertX X(左右)を反転するか。省略時は DEFAULT_INVERT_X。
			 * @param invertY Y(上下)を反転するか。省略時は DEFAULT_INVERT_Y。
			 */
			InvertAxisModifier(bool invertX = DEFAULT_INVERT_X,bool invertY = DEFAULT_INVERT_Y);
			virtual ~InvertAxisModifier() = default;


		public:
			/**
			 * @brief 指定軸だけ符号を反転した値を返す。
			 * @param value 加工前の値。
			 * @return 反転後の値。
			 */
			Vector2 Apply(const Vector2& value) const override;

			/**
			 * @brief X 反転が有効か。
			 */
			inline bool IsInvertX() const 
			{
				return invertX_; 
			}

			/**
			 * @brief Y 反転が有効か。
			 */
			inline bool IsInvertY() const
			{
				return invertY_; 
			}

			/**
			 * @brief X 反転を差し替える。
			 * @param invert true なら X の符号を反転する。
			 */
			inline void SetInvertX(bool invert)
			{
				invertX_ = invert; 
			}

			/**
			 * @brief Y 反転を差し替える。
			 * @param invert true なら Y の符号を反転する。
			 */
			inline void SetInvertY(bool invert) 
			{
				invertY_ = invert; 
			}


		public:
			static constexpr bool DEFAULT_INVERT_X = false; //! X 反転の初期値。オプション未適用時は反転しない。
			static constexpr bool DEFAULT_INVERT_Y = false; //! Y 反転の初期値。オプション未適用時は反転しない。
			static constexpr float INVERT_SIGN = -1.0f; //! 反転時に掛ける符号。
			static constexpr float NORMAL_SIGN = 1.0f; //! 反転しないときに掛ける符号。


		private:
			bool invertX_ = DEFAULT_INVERT_X; //! X を反転するか。
			bool invertY_ = DEFAULT_INVERT_Y; //! Y を反転するか。
		};
	}
}