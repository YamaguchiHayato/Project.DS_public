#include "stdafx.h"
#include "ShaderPreloadScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/UI/Logo/ShaderPreloadUI.h"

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
			/* BootLogoScene と同じく、ここで UI を生成する。*/
			pPreloadUI_ = NewGO<nsUI::ShaderPreloadUI>(0, "shaderPreloadUI");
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