#include "stdafx.h"
#include "ShaderPreloadScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/UI/Logo/ShaderPreloadUI.h"
#include "Src/UI/Title/TitleShared.h"

namespace
{
	/** @brief シェーダー事前コンパイル UI の優先度。*/
	constexpr int GO_PRIORITY_PRELOAD_UI = 0;
	/** @brief シェーダー事前コンパイル UI の名前。*/
	constexpr const char* GO_NAME_PRELOAD_UI = "shaderPreloadUI";
}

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
			/* 事前コンパイル案内 UI を出す。*/
			pPreloadUI_ = NewGO<nsUI::ShaderPreloadUI>(GO_PRIORITY_PRELOAD_UI, GO_NAME_PRELOAD_UI);

			/* メニュー用立ち絵を、シェーダー待ちの裏で読み始める。ここではまだ出さない。*/
			nsUI::TitleStage* pStage = nsUI::nsTitleShared::FindOrCreateTitleStage();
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
