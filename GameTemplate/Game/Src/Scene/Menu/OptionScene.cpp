#include "stdafx.h"
#include "OptionScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/UI/Option/OptionUI.h"
#include "Src/UI/Title/TitleShared.h"

namespace nsApp
{
	namespace nsScene
	{
		OptionScene::~OptionScene()
		{
			/* 生成した設定画面を破棄する。立ち絵は共有なので消さない。*/
			if (pOptionUI_ != nullptr)
			{
				DeleteGO(pOptionUI_);
				pOptionUI_ = nullptr;
			}

			/* 退場前に立ち絵を戻す（メニュー戻りで見えるように）。*/
			if (pTitleStage_ != nullptr)
			{
				pTitleStage_->SetVisible(true);
				pTitleStage_ = nullptr;
			}
		}


		bool OptionScene::Start()
		{
			/* 立ち絵は残すが、オプション中は見せない。*/
			pTitleStage_ = nsUI::nsTitleShared::FindOrCreateTitleStage();
			pTitleStage_->SetVisible(false);

			/* 設定の表示を生成する。*/
			pOptionUI_ = NewGO<nsUI::OptionUI>(nsUI::nsTitleShared::GO_PRIORITY_OPTION_UI, nsUI::nsTitleShared::GO_NAME_OPTION_UI);
			return true;
		}


		void OptionScene::Update()
		{
			/* まだ開いていなければ何もしない。*/
			if (pOptionUI_ == nullptr)
				return;

			/* 閉じられるまでは開いたままにする。*/
			if (!pOptionUI_->IsClose())
				return;

			/* GameFlow が無いときは遷移できない。*/
			if (pGameFlow_ == nullptr)
				return;

			/* 閉じたのでメニューへ戻る。保存は OptionUI 側で済んでいる。*/
			pGameFlow_->ChangeScene(EnSceneID::Menu);
		}
	}
}
