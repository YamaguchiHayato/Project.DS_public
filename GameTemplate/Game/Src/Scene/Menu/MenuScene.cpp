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
	const int GO_PRIORITY_DEFAULT = 0;													//!< NewGO 生成時の通常優先度。
	const char* GO_NAME_MENU = "menu";													//!< メニューUIのゲームオブジェクト名。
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

	/**
	 * @brief  ポインタ参照を受け取り、有効なら DeleteGO して nullptr を代入する。
	 * @tparam T   IGameObject 派生型。
	 * @param  ptr 破棄対象のポインタ参照。
	 */
	template <typename T>
	void SafeDeleteGO(T*& ptr)
	{
		if (ptr != nullptr)
		{
			DeleteGO(ptr);
			ptr = nullptr;
		}
	}
}


namespace nsApp
{
	namespace nsScene
	{
		MenuScene::~MenuScene()
		{
			/* 生成したUIと背景ステージを安全に破棄する。*/
			SafeDeleteGO(pMenuUI_);
			SafeDeleteGO(pTitleStage_);
		}


		bool MenuScene::Start()
		{
			/* メニューUIと背景モデルを生成。*/
			pMenuUI_ = NewGO<nsUI::TitleUI>(GO_PRIORITY_DEFAULT, GO_NAME_MENU);
			pMenuUI_->SetOpenAsMenu();

			pTitleStage_ = NewGO<nsUI::TitleStage>(GO_PRIORITY_DEFAULT, GO_NAME_TITLE_STAGE);
			pTitleStage_->SetVisible(true);

			/* 演出はシーン開始時に初期化しておく。*/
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

			/* メニューUIの更新。*/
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
			/* 立ち絵やメニュー表示は消さず、そのまま上から画面割れ演出を再生する。*/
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