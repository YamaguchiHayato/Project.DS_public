#include "stdafx.h"
#include "MenuScene.h"
#include "Src/UI/Title/TitleShared.h"

namespace nsApp
{
	namespace nsScene
	{
		void MenuScene::OnInitScene()
		{
			/* TitleScene から渡された TitleUI（すでにメニュー表示済み）を優先して引き継ぐ。*/
			pMenuUI_ = FindGO<nsUI::TitleUI>(nsUI::nsTitleShared::GO_NAME_TITLE_UI);
			if (pMenuUI_ == nullptr)
				pMenuUI_ = FindGO<nsUI::TitleUI>(nsUI::nsTitleShared::GO_NAME_MENU_UI);

			if (pMenuUI_ == nullptr)
			{
				/* Option 戻りなど、既存 UI が無いときだけメニュー直行で作る。*/
				pMenuUI_ = NewGO<nsUI::TitleUI>(nsUI::nsTitleShared::GO_PRIORITY_TITLE_UI, nsUI::nsTitleShared::GO_NAME_MENU_UI);
				pMenuUI_->SetOpenAsMenu();
			}
			else if (!pMenuUI_->IsMenuPhase())
			{
				/* 既存があるがメニュー段階でなければ入場処理を走らせる。*/
				pMenuUI_->EnterMenuPhase();
			}

			/* 立ち絵は UI と同じ Start で見えるようにする（Title から来た場合は既に出ている）。*/
			pTitleStage_ = nsUI::nsTitleShared::FindOrCreateTitleStage();
			pTitleStage_->SetVisible(true);
		}
	}
}
