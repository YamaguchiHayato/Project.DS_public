#include "stdafx.h"
#include "TitleScene.h"
#include "system/system.h"
#include "Src/Scene/GameFlow.h"
#include "Src/Scene/IScene.h"
#include "Src/UI/Title/TitleUI.h"
#include "Src/UI/Title/TitleStage.h"
#include "Src/InputObserver.h"
#include "Src/UI/VideoScreen.h"
#include "Src/Build/InGameLoader.h"
#pragma comment(lib, "Shell32.lib")


namespace
{
	/* GITHUB の行で開くページ。@todo 公開用のページを分けるなら差し替える。*/
	const wchar_t* sRepositoryUrl_ = L"https://github.com/YamaguchiHayato/Project.DS";
	const wchar_t* sShellVerbOpen_ = L"open";
	const Vector2 vStartImpactPos_(-450.0f, -146.0f);

	/**
	 * @brief 規定ブラウザで GitHub リポジトリページを開く。
	 */
	void OpenRepositoryPage()
	{
		ShellExecuteW(nullptr, sShellVerbOpen_, sRepositoryUrl_, nullptr, nullptr, SW_SHOWNORMAL);
	}
}

namespace nsApp
{
	namespace nsScene
	{
		TitleScene::~TitleScene()
		{
			/* 生成したタイトル本体を破棄する。*/
			if (pTitleUI_ != nullptr)
			{
				DeleteGO(pTitleUI_);
				pTitleUI_ = nullptr;
			}

			if (pVideoScreen_ != nullptr)
			{
				DeleteGO(pVideoScreen_);
				pVideoScreen_ = nullptr;
			}

			/* TitleStage は Option / Menu と共有するので、ここでは触らない。*/
			pTitleStage_ = nullptr;
		}


		bool TitleScene::Start()
		{
			/* 起動したらすぐにタイトルを出す。動画はタイトルでしばらく操作が無いときに流す。*/
			CreateTitle();
			screenShatter_.Init();
			waitingShatter_ = false;
			return true;
		}


		void TitleScene::Update()
		{
			/* START 演出中はメニュー入力を受けない。*/
			if (waitingShatter_)
			{
				screenShatter_.Update(g_gameTime->GetFrameDeltaTime());
				if (screenShatter_.IsFinished())
				{
					waitingShatter_ = false;
					pGameFlow_->ChangeScene(EnSceneID::Loading);
				}
				return;
			}

			/* 動画の再生中は、タイトルの入力を受け付けない。*/
			if (UpdateVideo())
				return;

			/* メニューで決まった行き先を実行する。*/
			if (pTitleUI_ != nullptr)
				ApplyTitleCommand(pTitleUI_->PopDecidedCommand());

			/* デバッグシーンへの近道。メニューには出していないので、キーだけで入れるようにしている。*/
			if (nsData::InputObserver::Get().IsTrigger(nsData::EnAction::OpenDebug))
				pGameFlow_->ChangeScene(EnSceneID::Debug);
		}


		void TitleScene::Render(RenderContext& rc)
		{
			/* 最前面に画面割れを描く。*/
			screenShatter_.Draw(rc);
		}


		bool TitleScene::UpdateVideo()
		{
			/* 動画を流していなければ、何もせずに先へ進ませる。*/
			if (pVideoScreen_ == nullptr)
				return false;

			/* 何かキーを押すか再生が終わるまでは、動画を流し続ける。*/
			const bool bIsSkip = (pTitleUI_ != nullptr) && pTitleUI_->IsAnyKeyTrigger();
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
			if (pTitleUI_ != nullptr)
			{
				pTitleUI_->SetVisible(false);
				pTitleUI_->SetInputActive(false);
			}

			nsUI::TitleStage* pStage = FindGO<nsUI::TitleStage>("titleStage");
			if (pStage != nullptr)
				pStage->SetVisible(false);

			/* 動画は流すたびに作り直す。VideoScreen は生成時に開いて最後まで読むと終わる作りのため。*/
			pVideoScreen_ = NewGO<nsUI::VideoScreen>(0, "videoScreen");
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
			if (pTitleUI_ != nullptr)
			{
				pTitleUI_->ResetToPressAnyKey();
				pTitleUI_->SetVisible(true);
				pTitleUI_->SetInputActive(true);
			}
		}


		void TitleScene::CreateTitle()
		{
			/* 2D表示(タイトル画像・メニュー)を生成する。*/
			if (pTitleUI_ == nullptr)
				pTitleUI_ = NewGO<nsUI::TitleUI>(0, "title");

			/* 立ち絵は ShaderPreload で先に作られるが、無いときはここで用意する。*/
			pTitleStage_ = FindGO<nsUI::TitleStage>("titleStage");
			if (pTitleStage_ == nullptr)
				pTitleStage_ = NewGO<nsUI::TitleStage>(1, "titleStage");
		}


		void TitleScene::BeginStartSequence()
		{
			/* 演出の前に立ち絵とメニューを片付ける。*/
			if (pTitleStage_ != nullptr)
			{
				DeleteGO(pTitleStage_);
				pTitleStage_ = nullptr;
			}
			else
			{
				nsUI::TitleStage* pStage = FindGO<nsUI::TitleStage>("titleStage");
				if (pStage != nullptr)
					DeleteGO(pStage);
			}

			if (pTitleUI_ != nullptr)
			{
				DeleteGO(pTitleUI_);
				pTitleUI_ = nullptr;
			}

			/* 画面割れ演出を再生する。*/
			screenShatter_.Play(vStartImpactPos_);
			waitingShatter_ = true;

			/* 演出の再生中の裏側で、ファイル読み込みだけを先行スタートさせる。*/
			nsSystem::nsLoading::InGameLoader& loader = nsSystem::nsLoading::InGameLoader::GetAsset();
			loader.ResetProgress();
			loader.Start();
		}


		void TitleScene::ApplyTitleCommand(nsUI::EnTitleCommand enCommand)
		{
			switch (enCommand)
			{
			case nsUI::EnTitleCommand::StartGame:
				BeginStartSequence();
				break;

			case nsUI::EnTitleCommand::Option:
				pGameFlow_->ChangeScene(EnSceneID::Option);
				break;

			case nsUI::EnTitleCommand::OpenGitHub:
				OpenRepositoryPage();
				break;

			case nsUI::EnTitleCommand::ExitGame:
				g_gameLoop.m_isLoop = false;
				break;

			case nsUI::EnTitleCommand::PlayDemo:
				StartDemoVideo();
				break;

			case nsUI::EnTitleCommand::OpenMenu:
				/*
				 * メニュー表示は TitleUI::EnterMenuPhase で完了済み。
				 * ここでシーン切替しない（切替待ちが入場直後の入力遅延になる）。
				 */
				break;

			default:
				break;
			}
		}
	}
}
