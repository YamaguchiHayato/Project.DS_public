#pragma once
#include "IInputModifier.h"

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   DeadZoneModifier.h
		 * @brief  スティックなどの遊びを切り捨て、外側を 0〜1 に張り直す。
		 * @details 入力ベクトルの長さが閾値未満なら Zero。
		 *          以上なら、遊びを除いた残りを外側へ再スケールし、方向は元のままにする。
		 *          エンジンの GamePad にもデッドゾーンはあるが、
		 *          Context 側で閾値を変えられるよう、ここでもう一段掛けられるようにする。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class DeadZoneModifier : public IInputModifier
		{
		public:
			/* コンストラクタとデストラクタ。*/
			explicit DeadZoneModifier(float threshold = DEFAULT_THRESHOLD);
			virtual ~DeadZoneModifier() = default;


		public:
			/**
			 * @brief デッドゾーンを適用する。
			 * @param value 加工前のスティックなど。
			 * @return 切り捨て・再スケール後の値。遊びの内側なら Zero。
			 */
			Vector2 Apply(const Vector2& value) const override;

			/**
			 * @brief いまの閾値を返す。
			 * @return 遊びの半径。
			 */
			inline float GetThreshold() const
			{
				return threshold_; 
			}

			/**
			 * @brief 閾値を差し替える。
			 * @param threshold 0〜1 を想定。範囲外は Apply 側で安全側に扱う。
			 */
			inline void SetThreshold(float threshold) 
			{
				threshold_ = threshold; 
			}


		public:
			static constexpr float DEFAULT_THRESHOLD = 0.24f; //! 既定の遊び半径。XInput 系でよく使う約 24% に合わせる。
			static constexpr float MIN_LENGTH = 0.0001f; //! 長さがこれ以下ならゼロ除算を避ける。
			static constexpr float MIN_RANGE = 0.0001f; //! 再スケール分母がこれ未満なら無効とみなす。
			static constexpr float FULL_RADIUS = 1.0f; //! スティック入力の外側半径。再スケールの「最大」側。


		private:
			float threshold_ = DEFAULT_THRESHOLD; //! 遊びの半径。
		};
	}
}