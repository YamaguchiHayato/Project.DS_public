#pragma once
#include "IInputModifier.h"

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   SensitivityModifier.h
		 * @brief  入力値に感度倍率を掛ける。
		 * @details オプションの感度数値そのものは持たない。
		 *          LocalPlayerController や Mapper が GraphicsSetting などから
		 *          SetScale で渡す。このクラスの仕事は乗算だけ。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class SensitivityModifier : public IInputModifier
		{
		public:
			/* コンストラクタとデストラクタ。*/
			explicit SensitivityModifier(float scale = DEFAULT_SCALE);
			virtual ~SensitivityModifier() = default;


		public:
			/**
			 * @brief 感度を掛けた値を返す。
			 * @param value 加工前の値。
			 * @return 各成分に scale を掛けたベクトル。
			 */
			Vector2 Apply(const Vector2& value) const override;

			/**
			 * @brief いまの倍率を返す。
			 * @return 感度倍率。
			 */
			inline float GetScale() const 
			{
				return scale_; 
			}

			/**
			 * @brief 倍率を差し替える。
			 * @param scale 1 で変化なし。0 なら常に Zero 相当。
			 */
			inline void SetScale(float scale)
			{
				scale_ = scale; 
			}


		public:
			static constexpr float DEFAULT_SCALE = 1.0f; //! 倍率の初期値。掛ける前後で値が変わらない。


		private:
			float scale_ = DEFAULT_SCALE; //! 感度倍率。
		};
	}
}