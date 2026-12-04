#include "stdafx.h"
#include "BootLogoScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/UI/Logo/TeamLogoUI.h"
#include "Src/System/AnyKeyInput.h"

namespace nsApp
{
	namespace nsScene
	{
		BootLogoScene::~BootLogoScene()
		{
			/* シーン破棄時に UI も消す。*/
			if (pLogoUI_ != nullptr)
			{
				DeleteGO(pLogoUI_);
				pLogoUI_ = nullptr;
			}
		}


		bool BootLogoScene::Start()
		{
			/* TitleScene と同じく、ここで UI を生成する。*/
			pLogoUI_ = NewGO<nsUI::TeamLogoUI>(0, "teamLogoUI");
			return true;
		}


		void BootLogoScene::Update()
		{
			if (pLogoUI_ == nullptr)
				return;

			/* スキップを UI へ伝える。*/
			if (nsSystem::IsAnyKeyPress() ||
				(g_pad[0] != nullptr && g_pad[0]->IsPressAnyKey()))
			{
				pLogoUI_->RequestSkip();
			}

			/* 演出終了 → Title。*/
			if (pLogoUI_->IsFinished())
			{
				if (pGameFlow_ != nullptr)
					pGameFlow_->ChangeScene(EnSceneID::Title);
			}
		}
	}
}