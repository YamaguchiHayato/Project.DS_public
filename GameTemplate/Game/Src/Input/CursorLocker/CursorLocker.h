#pragma once

namespace nsApp
{
	namespace nsInput
	{
		class MouseDevice;

		/**
		 * @file   CursorLocker.h
		 * @brief  視点用にカーソルを中央固定し、移動量を MouseDevice へ渡す。
		 * @details Win32 API はここに閉じる。表示／非表示と中央リセットだけ担当する。
		 *          ボタンやホイールの読み取りは MouseDevice のまま。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class CursorLocker
		{
		public:
			/* コンストラクタとデストラクタ。*/
			CursorLocker() = default;
			~CursorLocker(); // 何も継承していないため、デストラクタには virtual は付けない。


		public:
			/**
			 * @brief ロックを有効／無効にする。
			 * @param enable true で非表示＋中央固定。false で表示に戻す。
			 */
			void SetLocked(bool enable);

			/**
			 * @brief ロックOFF中でもカーソルを隠す／出す。
			 * @param visible true で表示、false で非表示。
			 */
			void SetCursorVisible(bool visible);

			/**
			 * @brief いまロック中か。
			 */
			inline bool IsLocked() const
			{
				return locked_;
			}

			/**
			 * @brief 1フレーム分の中央差分を取り、MouseDevice に渡す。
			 * @param mouse 視点Δの受け取り先。Update 済みであること。
			 * @details ロック中かつウィンドウが前景のときだけ差分を書く。
			 *          それ以外は MouseDevice 側の 0 のままにする。
			 */
			void Update(MouseDevice& mouse);


		private:
			/**
			 * @brief カーソルを表示状態へ戻す。
			 */
			void ShowCursorIfHidden();


		private:
			bool locked_ = false; //! 非表示・中央固定中か。
			bool cursorHidden_ = false; //! ShowCursor(FALSE) を呼んだか。
			POINT cursor_{};
			RECT clientRect_{};
			POINT center {};
		};
	}
}