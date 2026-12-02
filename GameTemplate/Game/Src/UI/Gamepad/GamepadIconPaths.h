#pragma once

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @file   GamepadIconPaths.h
		 * @brief  gamepad フォルダの DDS を読み、Sprite として持つ。
		 * @details PadConfigUI の生成／破棄に合わせて寿命を持たせる。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/26: 名前空間からクラスへ。
		 */
		class GamepadIconPaths
		{
		public:
			/**
			 * @enum EnIcon
			 * @brief コントローラー設定で使うアイコン。
			 * @details すべてのアイコンを読み込む必要はない。足りないアイコンは LoadOne で追加する。
			 */
			enum class EnIcon : unsigned char
			{
				Controller,
				ButtonAColor,
				ButtonBColor,
				ButtonXColor,
				ButtonYColor,
				Lb,
				Rb,
				Lt,
				Rt,
				DpadUp,
				DpadDown,
				DpadLeft,
				DpadRight,
				StickLPress,
				StickRPress,
				Menu,
				View,
				Count
			};

		public:
			/* コンストラクタとデストラクタ。*/
			GamepadIconPaths() = default;
			virtual ~GamepadIconPaths() = default;

			/**
			 * @brief 採用セットの DDS をすべて読む。
			 * @return 成功なら true。
			 */
			bool Start();

			/**
			 * @brief アイコン用 Sprite を返す。Start 前は nullptr。
			 * @param icon アイコン番号。
			 */
			Sprite* GetSprite(EnIcon icon);

			/**
			 * @brief 表示サイズ（スプライト空間）。未読込なら 0。
			 * @param icon アイコン番号。
			 */
			Vector2 GetDisplaySize(EnIcon icon) const;			

			/**
			 * @brief 1枚分を読む。
			 * @param icon アイコン番号。
			 * @param fileStem ファイル名の stem 部分。拡張子なし。
			 * @param displayW 表示幅。
			 * @param displayH 表示高さ。
			 */
			bool LoadOne(EnIcon icon, const char* fileStem, float displayW, float displayH);

			/**
			 * @brief stem からワイドパスを作る。
			 * @param out 出力先。260 文字以上のバッファを渡すこと。
			 * @param outCount 出力先のバッファサイズ。
			 * @param fileStem ファイル名の stem 部分。拡張子なし。
			 */
			static bool MakeWidePath(wchar_t* out, size_t outCount, const char* fileStem);


		private:
			static constexpr int ICON_COUNT = static_cast<int>(EnIcon::Count); //! アイコンの数。

			Texture textures_[ICON_COUNT]; //! DDS のテクスチャ。
			Sprite sprites_[ICON_COUNT]; //! DDS のスプライト。
			Vector2 sizes_[ICON_COUNT];	//! = {} は付けない（後述）。
			bool ready_ = false; //! すべてのアイコンを読み込んだか。
		};
	}
}