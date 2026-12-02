#include "stdafx.h"
#include "GamepadIconPaths.h"
#include <cstdio>

namespace
{
	const char* DIRECTORY = "Assets/image/gamepad/"; //! DDS のあるフォルダ。
	const char* SPRITE_FX = "Assets/shader/sprite.fx"; //! スプライト用のシェーダー。
	static constexpr float ICON_DISPLAY = 48.0f; //! リスト用アイコンの一辺。
	static constexpr float CONTROLLER_DISPLAY = 460.0f;
}


namespace nsApp
{
	namespace nsUI
	{
		bool GamepadIconPaths::MakeWidePath(wchar_t* out, size_t outCount, const char* fileStem)
		{
			/* 引数チェック。*/
			if (out == nullptr || outCount == 0 || fileStem == nullptr)
				return false;

			/* narrow 文字列を作る。*/
			char narrow[260] = {};
			if (sprintf_s(narrow, "%s%s.DDS", DIRECTORY, fileStem) <= 0)
				return false;

			/* ワイド文字列に変換する。*/
			size_t converted = 0;
			return mbstowcs_s(&converted, out, outCount, narrow, _TRUNCATE) == 0;
		}


		bool GamepadIconPaths::LoadOne(EnIcon icon, const char* fileStem, float displayW, float displayH)
		{
			/* 引数チェック。*/
			const int index = static_cast<int>(icon);
			wchar_t path[260] = {};

			/* アイコン番号が範囲外なら失敗。*/
			if (!MakeWidePath(path, 260, fileStem))
				return false;

			/* DDS を読む。*/
			textures_[index].InitFromDDSFile(path);

			/* スプライトを作る。*/
			SpriteInitData data;
			data.m_textures[0] = &textures_[index];
			data.m_fxFilePath = SPRITE_FX;
			data.m_width = static_cast<UINT>(displayW);
			data.m_height = static_cast<UINT>(displayH);
			data.m_alphaBlendMode = AlphaBlendMode_Trans;
			data.m_colorBufferFormat[0] = g_renderingEngine->GetMainRenderTarget().GetColorBufferFormat();
			sprites_[index].Init(data);

			/* 表示サイズを記録する。*/
			sizes_[index] = { displayW, displayH };
			return true;
		}


		bool GamepadIconPaths::Start()
		{
			/* 採用セットだけ読む。足りないアイコンは後から LoadOne を足す。*/
			LoadOne(EnIcon::Controller, "controller_xboxseries", CONTROLLER_DISPLAY, CONTROLLER_DISPLAY);
			LoadOne(EnIcon::ButtonAColor, "xbox_button_color_a", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::ButtonBColor, "xbox_button_color_b", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::ButtonXColor, "xbox_button_color_x", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::ButtonYColor, "xbox_button_color_y", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::Lb, "xbox_lb", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::Rb, "xbox_rb", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::Lt, "xbox_lt", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::Rt, "xbox_rt", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::DpadUp, "xbox_dpad_up", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::DpadDown, "xbox_dpad_down", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::DpadLeft, "xbox_dpad_left", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::DpadRight, "xbox_dpad_right", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::StickLPress, "xbox_stick_l_press", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::StickRPress, "xbox_stick_r_press", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::Menu, "xbox_button_menu", ICON_DISPLAY, ICON_DISPLAY);
			LoadOne(EnIcon::View, "xbox_button_view", ICON_DISPLAY, ICON_DISPLAY);

			/* すべてのアイコンを読み込んだ。*/
			ready_ = true;
			return true;
		}


		Sprite* GamepadIconPaths::GetSprite(EnIcon icon)
		{
			/* Start 前は nullptr を返す。*/
			if (!ready_)
				return nullptr;

			/* アイコン番号が範囲外なら nullptr を返す。*/
			const int index = static_cast<int>(icon);
			if (index < 0 || index >= ICON_COUNT)
				return nullptr;

			/* スプライトを返す。*/
			return &sprites_[index];
		}


		Vector2 GamepadIconPaths::GetDisplaySize(EnIcon icon) const
		{
			/* Start 前は 0 を返す。*/
			const int index = static_cast<int>(icon);

			/* アイコン番号が範囲外なら 0 を返す。*/
			if (index < 0 || index >= ICON_COUNT)
				return Vector2::Zero;

			/* 表示サイズを返す。*/
			return sizes_[index];
		}
	}
}