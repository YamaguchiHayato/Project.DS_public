#include "stdafx.h"
#include "ResultScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/Rule/MatchScore.h"
#include "Src/InputObserver.h"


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
			bool bWon = false;
			int iKillCount = 0;
			float fClearTime = 0.0f;
			if (pGameFlow_ != nullptr)
			{
				bWon = pGameFlow_->IsMatchWon();
				iKillCount = pGameFlow_->GetMatchKillCount();
				fClearTime = pGameFlow_->GetMatchClearTime();
			}

			/* 戦績からスコアを出して、集計の表示へ渡す。*/
			const nsRule::MatchScore stScore = nsRule::CalcMatchScore(iKillCount, fClearTime, bWon);
			stResultBoard_.Init(iKillCount, fClearTime, bWon, stScore);
			return true;
		}


		void ResultScene::Update()
		{
			/* 数え上げを進める。*/
			stResultBoard_.Update(g_gameTime->GetFrameDeltaTime());

			/* 直前の入力での即抜けを防ぐため、少しの間は受け付けない。*/
			fInputGuardTimer_ += g_gameTime->GetFrameDeltaTime();
			if (fInputGuardTimer_ < fInputGuardTime_)
				return;

			if (!nsData::InputObserver::Get().IsTrigger(nsData::EnAction::Confirm))
				return;

			/* 数え上げ中の Enter は飛ばすだけにする。もう一度押すとタイトルへ戻る。*/
			if (!stResultBoard_.IsTallyFinished())
			{
				stResultBoard_.SkipTally();
				return;
			}

			if (pGameFlow_ != nullptr)
				pGameFlow_->ChangeScene(EnSceneID::Title);
		}


		void ResultScene::Render(RenderContext& rc)
		{
			/* 集計を描画する。*/
			stResultBoard_.Draw(rc);
		}
	}
}
