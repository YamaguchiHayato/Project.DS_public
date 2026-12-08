#include "stdafx.h"
#include "MenuScene.h"
#include "system/system.h"
#include "Src/Scene/GameFlow.h"
#include "Src/UI/Title/TitleUI.h"
#include "Src/UI/Title/TitleStage.h"
#include "Src/Build/InGameLoader.h"
#include "Src/InputObserver.h"
#pragma comment(lib, "Shell32.lib")

namespace
{
	/*--------------------------------------------------------------------------*/
	/* 外部リンク・ゲームオブジェクト設定                                       */
	/*--------------------------------------------------------------------------*/
	const wchar_t* REPOSITORY_URL = L"https://github.com/YamaguchiHayato/Project.DS";	//!< GitHub リポジトリURL。
	const wchar_t* SHELL_VERB_OPEN = L"open";											//!< ShellExecuteW でブラウザを開く操作指定。
	const int GO_PRIORITY_MENU_UI = 0;													//!< メニューUIの優先度。
	const int GO_PRIORITY_TITLE_STAGE = 1;												//!< 立ち絵の優先度。
	const char* GO_NAME_TITLE_UI = "title";												//!< TitleScene から引き継ぐ UI 名。
	const char* GO_NAME_MENU = "menu";													//!< Option 戻りなどで新規生成するときの名。
	const char* GO_NAME_TITLE_STAGE = "titleStage";										//!< タイトル背景ステージのゲームオブジェクト名。

	/* START 行付近の着弾位置（TitleUI のメニュー1行目付近）。*/
	const Vector2 START_IMPACT_POS(-450.0f, -146.0f);

	/**
	 * @brief 規定ブラウザで GitHub リポジトリページを開く。
	 */
	void OpenRepositoryPage()
	{
		ShellExecuteW(nullptr, SHELL_VERB_OPEN, REPOSITORY_URL, nullptr, nullptr, SW_SHOWNORMAL);
	}
}


namespace nsApp
{
	namespace nsScene
	{
		MenuScene::~MenuScene()
		{
			/*
			 * TitleUI はこのシーンの所有物。Option へ出るときは破棄し、戻りで作り直す。
			 * TitleStage は ShaderPreload / Option と共有するので、ここでは触らない。
			 */
			if (pMenuUI_ != nullptr)
			{
				DeleteGO(pMenuUI_);
				pMenuUI_ = nullptr;
			}

			pTitleStage_ = nullptr;
		}


		bool MenuScene::Start()
		{
			/*
			 * TitleScene から渡された TitleUI（すでにメニュー表示済み）を優先して引き継ぐ。
			 * 無いとき（Option 戻りなど）だけ新規生成し、立ち絵も同じ Start 内で出す。
			 */
			pMenuUI_ = FindGO<nsUI::TitleUI>(GO_NAME_TITLE_UI);
			if (pMenuUI_ == nullptr)
				pMenuUI_ = FindGO<nsUI::TitleUI>(GO_NAME_MENU);

			if (pMenuUI_ == nullptr)
			{
				pMenuUI_ = NewGO<nsUI::TitleUI>(GO_PRIORITY_MENU_UI, GO_NAME_MENU);
				pMenuUI_->SetOpenAsMenu();
			}
			else if (!pMenuUI_->IsMenuPhase())
				pMenuUI_->EnterMenuPhase();

			/* 立ち絵は UI と同じ Start で見えるようにする（Title から来た場合は既に出ている）。*/
			pTitleStage_ = FindGO<nsUI::TitleStage>(GO_NAME_TITLE_STAGE);
			if (pTitleStage_ == nullptr)
				pTitleStage_ = NewGO<nsUI::TitleStage>(GO_PRIORITY_TITLE_STAGE, GO_NAME_TITLE_STAGE);
			pTitleStage_->SetVisible(true);

			screenShatter_.Init();
			waitingShatter_ = false;
			return true;
		}


		void MenuScene::Update()
		{
			/* 演出中はメニュー入力を受けない（立ち絵とUIはそのまま残して上にヒビを重ねる）。*/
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

			/* メニューUIの行き先を実行する。入力そのものは TitleUI::Update が行う。*/
			if (pMenuUI_ != nullptr)
				ApplyMenuCommand(pMenuUI_->PopDecidedCommand());

			/* デバッグ画面を開く。*/
			if (nsData::InputObserver::Get().IsTrigger(nsData::EnAction::OpenDebug))
				pGameFlow_->ChangeScene(EnSceneID::Debug);
		}


		void MenuScene::Render(RenderContext& rc)
		{
			/* 最前面に画面割れを描く。*/
			screenShatter_.Draw(rc);
		}


		void MenuScene::BeginStartSequence()
		{
			/* 演出の前に立ち絵とメニューを片付ける。*/
			if (pTitleStage_ != nullptr)
			{
				DeleteGO(pTitleStage_);
				pTitleStage_ = nullptr;
			}

			if (pMenuUI_ != nullptr)
			{
				DeleteGO(pMenuUI_);
				pMenuUI_ = nullptr;
			}

			/* 画面割れ演出を再生する。*/
			screenShatter_.Play(START_IMPACT_POS);
			waitingShatter_ = true;

			/* 演出の再生中（約0.9秒）の裏側で、ファイル読み込みだけを先行スタートさせる。*/
			nsSystem::nsLoading::InGameLoader& loader = nsSystem::nsLoading::InGameLoader::GetAsset();
			loader.ResetProgress();
			loader.Start();
		}


		void MenuScene::ApplyMenuCommand(nsUI::EnTitleCommand enCommand)
		{
			if (enCommand == nsUI::EnTitleCommand::StartGame)
			{
				BeginStartSequence();
				return;
			}

			/* 選んだメニューの種類に応じて処理を分岐させる。
			  ※ そこまで分岐がないので、if文で対応。
			   将来的にまだ増えるならmapで管理する。*/
			if (enCommand == nsUI::EnTitleCommand::Option)
			{
				pGameFlow_->ChangeScene(EnSceneID::Option);
				return;
			}

			if (enCommand == nsUI::EnTitleCommand::OpenGitHub)
			{
				OpenRepositoryPage();
				return;
			}

			if (enCommand == nsUI::EnTitleCommand::ExitGame)
			{
				g_gameLoop.m_isLoop = false;
				return;
			}
		}
	}
}
