#pragma once

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   IInputTrigger.h
		 * @brief  生の押下から「アクションが成立したか」を判定する口。
		 * @details Down / Pressed / Hold / Toggle など、判定の種類ごとに具象を分ける。
		 *          デバイスの読み取りや感度・デッドゾーンはここでは行わない。
		 *          押した瞬間や長押しは前フレームの状態が必要なので、Update は非 const。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class IInputTrigger
		{
		public:
			/* デストラクタ。*/
			virtual ~IInputTrigger() = default;

			/**
			 * @brief 1フレーム分の押下を受け取り、成立したかを返す。
			 * @param isPress    いま物理入力が押されているか(Device 側の結果)。
			 * @param deltaTime 前フレームからの経過秒。Hold 以外では使わなくてもよい。
			 * @return このフレームでアクションを成立とみなすなら true。
			 * @details Toggle だけは「エッジ」ではなく「いまラッチが ON か」を返す。
			 *          戻り値の意味は具象クラスの @details を参照すること。
			 */
			virtual bool Update(bool isPress, float deltaTime) = 0;

			/**
			 * @brief 内部状態を初期化する。
			 * @details 前フレーム押下・長押し経過・トグル ON などを捨てる。
			 *          Context 切替やポーズ復帰で、押しっぱなしを誤検出しないために呼ぶ。
			 */
			virtual void Reset() = 0;
		};
	}
}