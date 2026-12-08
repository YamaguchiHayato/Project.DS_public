#include "stdafx.h"
#include "TitleScene.h"
#include "Src/UI/Title/TitleShared.h"
#include "Src/UI/VideoScreen.h"

namespace nsApp
{
	namespace nsScene
	{
		TitleScene::~TitleScene()
		{
			/* デモ動画だけこのクラスの所有物。pMenuUI_ の破棄は基底デストラクタが行う。*/
			if (pVideoScreen_ != nullptr)
			{
				DeleteGO(pVideoScreen_);
				pVideoScreen_ = nullptr;
			}
		}

		void TitleScene::OnInitScene()
		{
			/* 2D 表示（タイトル画像・メニュー）を生成する。*/
			if (pMenuUI_ == nullptr)
				pMenuUI_ = NewGO<nsUI::TitleUI>(nsUI::nsTitleShared::GO_PRIORITY_TITLE_UI, nsUI::nsTitleShared::GO_NAME_TITLE_UI);

			/* 立ち絵は ShaderPreload で先に作られるが、無いときはここで用意する。*/
			pTitleStage_ = nsUI::nsTitleShared::FindOrCreateTitleStage();
		}

		bool TitleScene::OnPreMenuUpdate()
		{
			/* 動画の再生中は、タイトルの入力を受け付けない。*/
			return UpdateVideo();
		}

		void TitleScene::OnCustomMenuCommand(nsUI::EnTitleCommand enCommand)
		{
			/* 無操作タイムアウトからのデモ動画再生のみ。*/
			if (enCommand == nsUI::EnTitleCommand::PlayDemo)
				StartDemoVideo();
		}

		bool TitleScene::UpdateVideo()
		{
			/* 動画を流していなければ、何もせずに先へ進ませる。*/
			if (pVideoScreen_ == nullptr)
				return false;

			/* 何かキーを押すか再生が終わるまでは、動画を流し続ける。*/
			const bool bIsSkip = (pMenuUI_ != nullptr) && pMenuUI_->IsAnyKeyTrigger();
			if (!bIsSkip && !pVideoScreen_->IsEnd())
				return true;

			StopDemoVideo();
			return true;
		}

		void TitleScene::StartDemoVideo()
		{
			/* すでに流していれば何もしない。*/
			if (pVideoScreen_ != nullptr)
				return;

			/* タイトルとモデルを隠し、入力も止める。動画を飛ばすキーでメニューが動かないようにするため。*/
			if (pMenuUI_ != nullptr)
			{
				pMenuUI_->SetVisible(false);
				pMenuUI_->SetInputActive(false);
			}

			nsUI::TitleStage* pStage = pTitleStage_;
			if (pStage == nullptr)
				pStage = FindGO<nsUI::TitleStage>(nsUI::nsTitleShared::GO_NAME_TITLE_STAGE);
			if (pStage != nullptr)
				pStage->SetVisible(false);

			/* 動画は流すたびに作り直す。VideoScreen は生成時に開いて最後まで読むと終わる作りのため。*/
			pVideoScreen_ = NewGO<nsUI::VideoScreen>(nsUI::nsTitleShared::GO_PRIORITY_VIDEO_SCREEN, nsUI::nsTitleShared::GO_NAME_VIDEO_SCREEN);
		}

		void TitleScene::StopDemoVideo()
		{
			/* 動画を片付ける。*/
			if (pVideoScreen_ != nullptr)
			{
				DeleteGO(pVideoScreen_);
				pVideoScreen_ = nullptr;
			}

			/* PRESS ANY KEY の画面に戻して、もう一度表示する。モデルは次のフレームで段階に合わせて隠れる。*/
			if (pMenuUI_ != nullptr)
			{
				pMenuUI_->ResetToPressAnyKey();
				pMenuUI_->SetVisible(true);
				pMenuUI_->SetInputActive(true);
			}
		}
	}
}
