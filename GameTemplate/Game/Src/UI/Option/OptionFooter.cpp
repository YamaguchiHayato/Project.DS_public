#include "stdafx.h"
#include "OptionFooter.h"
#include "OptionCanvas.h"
#include "OptionStyle.h"

namespace
{
	/* --- 説明文 --- */
	constexpr float DESCRIPTION_POS_X = 0.0f; //! 説明文の中心 X。
	constexpr float DESCRIPTION_POS_Y = -350.0f; //! 説明文の中心 Y。
	constexpr float DESCRIPTION_SCALE = 0.5f; //! 説明文の大きさ。
	const Vector2 DESCRIPTION_POSITION = { DESCRIPTION_POS_X, DESCRIPTION_POS_Y };

	/* --- 操作ガイド --- */
	constexpr float GUIDE_POS_X = 900.0f; //! 操作ガイドの右端 X。
	constexpr float GUIDE_POS_Y = -500.0f; //! 操作ガイドの Y。
	constexpr float GUIDE_SCALE = 0.4f; //! 操作ガイドの大きさ。
	const Vector2 GUIDE_POSITION = { GUIDE_POS_X, GUIDE_POS_Y };

	/* キーボードとパッドの両方を案内する。*/
	const wchar_t* GUIDE_TEXT = L"十字/WS 選択   左右/AD 変更   LB/RB・QE タブ   Y/R 初期化   B/Esc 戻る";
}


namespace nsApp
{
	namespace nsUI
	{
		void OptionFooter::Draw(RenderContext& rc, OptionCanvas& canvas, const OptionEntry* entry) const
		{
			/* 選んでいる行の説明。*/
			if (entry != nullptr)
				canvas.DrawString(rc, entry->description, DESCRIPTION_POSITION, DESCRIPTION_SCALE, nsOptionStyle::TEXT_LIGHT, TextAlign::Center);

			/* 右下の操作ガイド。*/
			canvas.DrawString(rc, GUIDE_TEXT, GUIDE_POSITION, GUIDE_SCALE, nsOptionStyle::TEXT_LIGHT, TextAlign::Right);
		}
	}
}