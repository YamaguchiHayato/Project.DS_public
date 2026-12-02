#pragma once


namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   IInputModifier.h
		 * @brief  アナログ入力(主に Vector2)を1段加工する口。
		 * @details デッドゾーン・感度・軸反転など、加工の種類ごとに具象クラスを分ける。
		 *          デバイスの生読みや、押した瞬間の判定はここでは行わない。
		 *          Apply は const。状態を変える加工が必要なら、別の仕組みを足す。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class IInputModifier
		{
		public:
			/* デストラクタ。*/
			virtual ~IInputModifier() = default;

			/**
			 * @brief 入力値を加工して返す。
			 * @param value 加工前の値(例: スティック、マウスの視点Δ)。
			 * @return 加工後の値。入力なしとみなす場合は Zero を返してよい。
			 */
			virtual Vector2 Apply(const Vector2& value) const = 0;
		};
	}
}