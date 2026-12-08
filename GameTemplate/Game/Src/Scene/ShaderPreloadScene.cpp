#include "stdafx.h"
#include "ShaderPreloadScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/UI/Logo/ShaderPreloadUI.h"
#include "Src/UI/Title/TitleStage.h"

namespace nsApp
{
	namespace nsScene
	{
		ShaderPreloadScene::~ShaderPreloadScene()
		{
			/* シーン破棄時に UI も消す。*/
			if (pPreloadUI_ != nullptr)
			{
				DeleteGO(pPreloadUI_);
				pPreloadUI_ = nullptr;
			}
		}


		bool ShaderPreloadScene::Start()
		{
			pPreloadUI_ = NewGO<nsUI::ShaderPreloadUI>(0, "shaderPreloadUI");

			/* メニュー用立ち絵を、シェーダー待ちの裏で読み始める。*/
			nsUI::TitleStage* pStage = FindGO<nsUI::TitleStage>("titleStage");
			if (pStage == nullptr)
				pStage = NewGO<nsUI::TitleStage>(1, "titleStage");
			pStage->SetVisible(false);

			return true;
		}


		void ShaderPreloadScene::Update()
		{
			/* UI がまだ生成されていなければ何もしない。*/
			if (pPreloadUI_ == nullptr)
				return;

			/* 完了するまでスキップ不可。終わったらロゴへ。*/
			if (pPreloadUI_->IsFinished() && pGameFlow_ != nullptr)
				pGameFlow_->ChangeScene(EnSceneID::Logo);
		}
	}
}