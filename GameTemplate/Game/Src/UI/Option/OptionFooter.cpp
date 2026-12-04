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

			/* 初回だけ文言をセットする（Draw が const のため）。*/
			if (!guideReady_)
			{
				guideText_.SetTexts(
					L"WS 選択   AD 変更   QE タブ   R 初期化   Esc 戻る",
					L"十字 選択   左右 変更   LB/RB タブ   Y 初期化   B 戻る");
				guideReady_ = true;
			}

			/* ガイドテキストの描画。*/
			canvas.DrawString(rc, guideText_.GetText(), GUIDE_POSITION, GUIDE_SCALE, nsOptionStyle::TEXT_LIGHT, TextAlign::Right);
		}
	}
}