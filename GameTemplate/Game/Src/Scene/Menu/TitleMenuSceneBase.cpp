#include "stdafx.h"
#include "TitleMenuSceneBase.h"
#include "system/system.h"
#include "Src/Scene/GameFlow.h"
#include "Src/UI/Title/TitleShared.h"
#include "Src/Build/InGameLoader.h"
#include "Src/InputObserver.h"
#pragma comment(lib, "Shell32.lib")

namespace nsApp
{
	namespace nsScene
	{
		TitleMenuSceneBase::~TitleMenuSceneBase()
		{
			/* TitleUI はこの基底の所有物。Option へ出るときは破棄し、戻りで作り直す。*/
			if (pMenuUI_ != nullptr)
			{
				DeleteGO(pMenuUI_);
				pMenuUI_ = nullptr;
			}

			/* TitleStage は ShaderPreload / Option と共有するので、ここでは触らない。*/
			pTitleStage_ = nullptr;
		}

		bool TitleMenuSceneBase::Start()
		{
			/* 派生ごとの UI・立ち絵の用意。*/
			OnInitScene();

			/* 画面割れ演出の初期化。再生は BeginStartSequence で行う。*/
			screenShatter_.Init();
			bWaitingShatter_ = false;
			return true;
		}

		void TitleMenuSceneBase::Update()
		{
			/* START 演出中はメニュー入力を受けない（立ち絵と UI はそのまま残して上にヒビを重ねる）。*/
			if (bWaitingShatter_)
			{
				screenShatter_.Update(g_gameTime->GetFrameDeltaTime());
				if (screenShatter_.IsFinished())
				{
					bWaitingShatter_ = false;
					if (pGameFlow_ != nullptr)
						pGameFlow_->ChangeScene(EnSceneID::Loading);
				}
				return;
			}

			/* 派生側がメニュー入力を止めたい期間（例: デモ動画再生中）。*/
			if (OnPreMenuUpdate())
				return;

			/* メニュー UI の行き先を実行する。入力そのものは TitleUI::Update が行う。*/
			if (pMenuUI_ != nullptr)
				ApplyMenuCommand(pMenuUI_->PopDecidedCommand());

			/* デバッグ画面への近道。メニューには出していないので、キーだけで入れる。*/
			if (nsData::InputObserver::Get().IsTrigger(nsData::EnAction::OpenDebug))
			{
				if (pGameFlow_ != nullptr)
					pGameFlow_->ChangeScene(EnSceneID::Debug);
			}
		}

		void TitleMenuSceneBase::Render(RenderContext& rc)
		{
			/* 最前面に画面割れを描く。*/
			screenShatter_.Draw(rc);
		}

		void TitleMenuSceneBase::BeginStartSequence()
		{
			/* 演出の前に立ち絵とメニューを片付ける。*/
			nsUI::nsTitleShared::DestroyTitleStage(pTitleStage_);

			if (pMenuUI_ != nullptr)
			{
				DeleteGO(pMenuUI_);
				pMenuUI_ = nullptr;
			}

			/* 画面割れ演出を再生する。着弾位置は START 行付近。*/
			const Vector2 vImpactPos(nsUI::nsTitleShared::START_IMPACT_POS_X, nsUI::nsTitleShared::START_IMPACT_POS_Y);
			screenShatter_.Play(vImpactPos);
			bWaitingShatter_ = true;

			/* 演出の再生中の裏側で、ファイル読み込みだけを先行スタートさせる。*/
			nsSystem::nsLoading::InGameLoader& loader = nsSystem::nsLoading::InGameLoader::GetAsset();
			loader.ResetProgress();
			loader.Start();
		}

		void TitleMenuSceneBase::ApplyMenuCommand(nsUI::EnTitleCommand enCommand)
		{
			/* None は無視する。*/
			if (enCommand == nsUI::EnTitleCommand::None)
				return;

			/* START → 画面割れ＋先行ロード。*/
			if (enCommand == nsUI::EnTitleCommand::StartGame)
			{
				BeginStartSequence();
				return;
			}

			/* OPTION → 設定画面へ。*/
			if (enCommand == nsUI::EnTitleCommand::Option)
			{
				if (pGameFlow_ != nullptr)
					pGameFlow_->ChangeScene(EnSceneID::Option);
				return;
			}

			/* GITHUB → ブラウザでリポジトリを開く。*/
			if (enCommand == nsUI::EnTitleCommand::OpenGitHub)
			{
				nsUI::nsTitleShared::OpenRepositoryPage();
				return;
			}

			/* END → ゲームループを止める。*/
			if (enCommand == nsUI::EnTitleCommand::ExitGame)
			{
				g_gameLoop.m_isLoop = false;
				return;
			}

			/* 上記以外（PlayDemo など）は派生へ。*/
			OnCustomMenuCommand(enCommand);
		}
	}
}
