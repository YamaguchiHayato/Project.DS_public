#include "stdafx.h"
#include "TitleMenuSceneBase.h"
#include "system/system.h"
#include "Src/Scene/GameFlow.h"
#include "Src/UI/Title/TitleShared.h"
#include "Src/UI/Option/OptionUI.h"
#include "Src/Build/InGameLoader.h"
#include "Src/InputObserver.h"
#include "Src/Debug/MenuSmokeTest.h"
#pragma comment(lib, "Shell32.lib")

namespace nsApp
{
	namespace nsScene
	{
		TitleMenuSceneBase::~TitleMenuSceneBase()
		{
			/* オーバーレイの設定が残っていれば片付ける。*/
			if (pOptionUI_ != nullptr)
			{
				DeleteGO(pOptionUI_);
				pOptionUI_ = nullptr;
			}

			/* TitleUI はこの基底の所有物。*/
			if (pMenuUI_ != nullptr)
			{
				DeleteGO(pMenuUI_);
				pMenuUI_ = nullptr;
			}

			/* TitleStage は ShaderPreload と共有するので、ここでは触らない。*/
			pTitleStage_ = nullptr;
		}


		bool TitleMenuSceneBase::Start()
		{
			if (nsDebug::IsInGameSmokeTest())
				nsDebug::AppendInGameSmokeLog("title_start_enter");

			/* 派生ごとの UI・立ち絵の用意。*/
			OnInitScene();
			if (nsDebug::IsInGameSmokeTest())
				nsDebug::AppendInGameSmokeLog("title_on_init_done");

			/* Option を事前生成し、開くまで非表示にする（同フレーム入力のため）。*/
			EnsureOptionOverlay();
			if (nsDebug::IsInGameSmokeTest())
				nsDebug::AppendInGameSmokeLog("title_option_done");

			/* 画面割れ演出の初期化。再生は BeginStartSequence で行う。*/
			screenShatter_.Init();
			bWaitingShatter_ = false;
			if (nsDebug::IsInGameSmokeTest())
				nsDebug::AppendInGameSmokeLog("title_start_done");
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
					{
						pGameFlow_->SetLoadingExit(EnLoadingExit::InGame);
						pGameFlow_->ChangeScene(EnSceneID::Loading);
					}
				}
				return;
			}

			/* オプション中はメニュー入力を止める（Pause と同じオーバーレイ）。*/
			if (UpdateOption())
				return;

			/* 本編スモーク時は立ち絵ロード完了後に実ルートで本編開始へ進む。*/
			if (nsDebug::IsInGameSmokeTest())
			{
				static bool sLoggedUpdate = false;
				if (!sLoggedUpdate)
				{
					sLoggedUpdate = true;
					nsDebug::AppendInGameSmokeLog("title_update_first");
				}
				if (pTitleStage_ == nullptr)
					pTitleStage_ = FindGO<nsUI::TitleStage>(nsUI::nsTitleShared::GO_NAME_TITLE_STAGE);
				if (pTitleStage_ != nullptr && pTitleStage_->IsLoaded())
				{
					nsDebug::AppendInGameSmokeLog("title_begin_start_sequence");
					BeginStartSequence();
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
			/* 演出の前に設定・メニューを片付け、立ち絵は隠すだけ（破棄しない＝タイトル戻りを速くする）。*/
			if (pOptionUI_ != nullptr)
			{
				pOptionUI_->CloseOverlay();
				DeleteGO(pOptionUI_);
				pOptionUI_ = nullptr;
			}

			if (pTitleStage_ == nullptr)
				pTitleStage_ = FindGO<nsUI::TitleStage>(nsUI::nsTitleShared::GO_NAME_TITLE_STAGE);
			if (pTitleStage_ != nullptr)
				pTitleStage_->SetVisible(false);

			/* TitleUI も破棄せず隠すだけ（ポーズからのタイトル戻りで即表示するため）。所有権は手放す。*/
			if (pMenuUI_ != nullptr)
			{
				pMenuUI_->SetVisible(false);
				pMenuUI_->SetInputActive(false);
				pMenuUI_->Deactivate();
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


		void TitleMenuSceneBase::EnsureOptionOverlay()
		{
			/* 既存があればそれを閉じた状態で使う。*/
			if (pOptionUI_ == nullptr)
				pOptionUI_ = FindGO<nsUI::OptionUI>(nsUI::nsTitleShared::GO_NAME_OPTION_UI);

			if (pOptionUI_ == nullptr)
			{
				pOptionUI_ = NewGO<nsUI::OptionUI>(nsUI::nsTitleShared::GO_PRIORITY_OPTION_UI, nsUI::nsTitleShared::GO_NAME_OPTION_UI);
				pOptionUI_->PrepareAsOverlay();
				return;
			}

			/* 既にあれば待機状態へ。*/
			pOptionUI_->PrepareAsOverlay();
		}


		void TitleMenuSceneBase::OpenOption()
		{
			/* 事前生成が無ければ用意する。*/
			EnsureOptionOverlay();
			if (pOptionUI_ == nullptr)
				return;

			/* 立ち絵を隠し、メニュー入力・描画を止める。*/
			if (pTitleStage_ == nullptr)
				pTitleStage_ = nsUI::nsTitleShared::FindOrCreateTitleStage();
			if (pTitleStage_ != nullptr)
				pTitleStage_->SetVisible(false);

			if (pMenuUI_ != nullptr)
			{
				pMenuUI_->SetVisible(false);
				pMenuUI_->SetInputActive(false);
			}

			/* すでに Start 済みの OptionUI を同フレームで開く。*/
			pOptionUI_->OpenOverlay();
		}


		bool TitleMenuSceneBase::UpdateOption()
		{
			/* OptionUI が無ければメニューを進めてよい。*/
			if (pOptionUI_ == nullptr || !pOptionUI_->IsOpen())
				return false;

			/* 閉じたら待機に戻し、メニューと立ち絵を戻す。*/
			if (pOptionUI_->IsClose())
			{
				pOptionUI_->CloseOverlay();

				if (pMenuUI_ != nullptr)
				{
					pMenuUI_->SetVisible(true);
					pMenuUI_->SetInputActive(true);
				}

				if (pTitleStage_ == nullptr)
					pTitleStage_ = FindGO<nsUI::TitleStage>(nsUI::nsTitleShared::GO_NAME_TITLE_STAGE);
				if (pTitleStage_ != nullptr)
					pTitleStage_->SetVisible(true);

				return false;
			}

			/* オプション操作中。*/
			return true;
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

			/* OPTION → オーバーレイで開く（ChangeScene しない）。*/
			if (enCommand == nsUI::EnTitleCommand::Option)
			{
				OpenOption();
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
