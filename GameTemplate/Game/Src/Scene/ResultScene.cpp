#include "stdafx.h"
#include "ResultScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/Rule/MatchScore.h"
#include "Src/InputObserver.h"
#include "Src/Scene/Live/LiveTransition.h"


namespace
{
	const float fInputGuardTime_ = 0.4f;	//! 入力を受け付けるまでの猶予(秒)。本編で押していた Enter で即抜けしないように。
}

namespace nsApp
{
	namespace nsScene
	{
		bool ResultScene::Start()
		{
			/* GameFlow が保持する戦績を取り出す(無ければ敗北・0として扱う)。*/
			int iKillCount = 0;
			float fClearTime = 0.0f;
			if (pGameFlow_ != nullptr)
			{
				bWon_ = pGameFlow_->IsMatchWon();
				iKillCount = pGameFlow_->GetMatchKillCount();
				fClearTime = pGameFlow_->GetMatchClearTime();
			}

			/* 戦績からスコアを出して、集計の表示へ渡す。*/
			const nsRule::MatchScore stScore = nsRule::CalcMatchScore(iKillCount, fClearTime, bWon_);
			stResultBoard_.Init(iKillCount, fClearTime, bWon_, stScore);
			return true;
		}


		void ResultScene::Update()
		{
			const float fDeltaTime = g_gameTime->GetFrameDeltaTime();

			/* 数え上げを進める。*/
			stResultBoard_.Update(fDeltaTime);

			/* 分岐のボタンを出したあとは、ボタンに入力を任せて行き先が決まるのを待つ。*/
			if (bIsCommandBarReady_)
			{
				stCommandBar_.Update(fDeltaTime);
				ApplyResultCommand(stCommandBar_.PopDecidedCommand());
				return;
			}

			/*
			 * 数え上げが終わったらボタンを出す。
			 * 入力はこのフレームでは渡さない。飛ばすために押した Enter で、そのまま行き先まで決まらないように。
			 */
			if (stResultBoard_.IsTallyFinished())
			{
				stCommandBar_.Init(bWon_);
				bIsCommandBarReady_ = true;
				return;
			}

			/* 直前の入力での即抜けを防ぐため、少しの間は受け付けない。*/
			fInputGuardTimer_ += fDeltaTime;
			if (fInputGuardTimer_ < fInputGuardTime_)
				return;

			/* 数え上げ中の Enter は飛ばす。*/
			if (nsData::InputObserver::Get().IsTrigger(nsData::EnAction::Confirm))
				stResultBoard_.SkipTally();
		}


		void ResultScene::Render(RenderContext& rc)
		{
			/* 集計を描画し、出したあとは分岐のボタンを重ねる。*/
			stResultBoard_.Draw(rc);

			if (bIsCommandBarReady_)
				stCommandBar_.Draw(rc);
		}


		void ResultScene::ApplyResultCommand(nsUI::EnResultCommand enCommand)
		{
			if (pGameFlow_ == nullptr || bIsLeaving_)
				return;

			switch (enCommand)
			{
			case nsUI::EnResultCommand::WinningLive:
			{
				/* ダイヤモンドワイプで閉じてからライブへ。ライブの読み込みの間はローディング表示を出す。*/
				LiveTransition* pTransition = NewGO<LiveTransition>(LiveTransition::iPriority_, LiveTransition::sObjectName_);
				pTransition->Begin(pGameFlow_, EnSceneID::WinningLive, false);
				bIsLeaving_ = true;
				break;
			}

			case nsUI::EnResultCommand::Title:
				pGameFlow_->ChangeScene(EnSceneID::Title);
				bIsLeaving_ = true;
				break;

			default:
				break;
			}
		}
	}
}
