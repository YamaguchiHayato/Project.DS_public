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
			/* 生成した設定画面を破棄する。立ち絵はメニューと共有するので消さない。*/
			if (pOptionUI_ != nullptr)
			{
				DeleteGO(pOptionUI_);
				pOptionUI_ = nullptr;
			}
		}


		bool OptionScene::Start()
		{
			/* メニューと同じ立ち絵を使い回す。無ければだけ作る。*/
			pTitleStage_ = nsUI::nsTitleShared::FindOrCreateTitleStage();
			pTitleStage_->SetVisible(true);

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
