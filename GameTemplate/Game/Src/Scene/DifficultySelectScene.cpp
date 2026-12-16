#include "stdafx.h"
#include "DifficultySelectScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/Data/Status/DifficultySetting.h"
#include "Src/UI/Difficulty/DifficultySelectUI.h"
#include "Src/UI/Title/TitleShared.h"

namespace nsApp
{
	namespace nsScene
	{
		DifficultySelectScene::~DifficultySelectScene()
		{
			/* シーン破棄時に難易度選択 UI も破棄する。*/
			if (pDifficultyUI_ != nullptr)
			{
				DeleteGO(pDifficultyUI_);
				pDifficultyUI_ = nullptr;
			}
		}


		bool DifficultySelectScene::Start()
		{
			/* 難易度選択 UI を生成する。*/
			pDifficultyUI_ = NewGO<nsUI::DifficultySelectUI>(
				nsUI::nsTitleShared::GO_PRIORITY_DIFFICULTY_UI,
				nsUI::nsTitleShared::GO_NAME_DIFFICULTY_UI
			);
			return true;
		}


		void DifficultySelectScene::Update()
		{
			/* UI か GameFlow が無ければ何もしない。*/
			if (pDifficultyUI_ == nullptr || pGameFlow_ == nullptr)
				return;

			/* 決定演出が完了したら難易度を保存して Loading へ進む。*/
			if (pDifficultyUI_->IsDecided())
			{
				nsData::DifficultySetting::Get().SetDifficulty(pDifficultyUI_->GetSelectedDifficulty());
				pGameFlow_->SetLoadingExit(EnLoadingExit::InGame);
				pGameFlow_->ChangeScene(EnSceneID::Loading);
				return;
			}

			/* キャンセルされたらタイトルメニューへ戻る。*/
			if (pDifficultyUI_->IsCancelled())
				pGameFlow_->ChangeScene(EnSceneID::Menu);
		}
	}
}