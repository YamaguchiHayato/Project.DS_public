#pragma once

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   IInputDevice.h
		 * @brief  物理デバイス1台ぶんの生入力を読む口。
		 * @details キー割り当て・感度・押した瞬間の判定はここでは行わない。
		 *          エンジンの BeginFrame(パッド／マウス更新)より後に Update を呼ぶこと。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class IInputDevice
		{
		public:
			/* デストラクタ。*/
			virtual ~IInputDevice() = default;

			/**
			 * @brief 入力デバイスの更新処理。
			 */
			virtual void Update() = 0;

			/**
			 * @brief このデバイス上で、指定コードがいま押されているか。
			 * @param code デバイスごとの番号(VK / EnMouseButton / ホイール定数 / EnButton)。
			 * @return 押されていれば true。未接続・無効コードは false。
			 * @details ホイール上下や型変換は各具象クラスが担当する。
			 *          Mapper は kind → デバイス添え字の表引きだけでここへ委譲する。
			 */
			virtual bool IsPressed(int code) const = 0;
		};
	}
}