#include "stdafx.h"
#include "LiveTransition.h"
#include "Src/Scene/GameFlow.h"
#include "Src/Scene/WinningLiveScene.h"
#include <cmath>

namespace
{
	/* ワイプ。白い画像に暗い色を掛けて、ライブの暗転(黒)とつながる色の幕にする。*/
	const char* sWipeSpritePath_ = "Assets/sprite/white.dds";	//! 幕の画像。
	const float fScreenWidth_ = 1920.0f;						//! 幕の幅(画面いっぱい)。
	const float fScreenHeight_ = 1080.0f;						//! 幕の高さ。
	const Vector4 vWipeColor_ = { 0.02f, 0.02f, 0.035f, 1.0f };	//! 幕の色(ほぼ黒の紺)。
	const float fWipeTiling_ = 16.0f;							//! ひし形の細かさ(画面の縦横に並ぶ数)。
	const float fCloseSecond_ = 0.7f;							//! 閉じるのにかける秒数。
	const float fOpenSecond_ = 0.5f;							//! 開くのにかける秒数。
	const float fMinLoadSecond_ = 0.8f;							//! ローディング表示を最低これだけは見せる秒数(一瞬で消えてちらつかないように)。

	/* ローディング表示。画面中央が原点で、上が +Y。文字は左上が基準。右下に置く。*/
	const Vector3 vLoadingFontPos_ = { 560.0f, -400.0f, 0.0f };	//! 「NOW LOADING」の左上。
	const float fLoadingFontScale_ = 0.9f;						//! 「NOW LOADING」の大きさ。
	const Vector3 vCountFontPos_ = { 562.0f, -445.0f, 0.0f };	//! 読み込んだ数の左上。
	const float fCountFontScale_ = 0.6f;						//! 読み込んだ数の大きさ。
	const Vector4 vFontColor_ = { 0.9f, 0.9f, 0.95f, 1.0f };	//! 文字の色。
	const Vector3 vSpinnerPos_ = { 520.0f, -418.0f, 0.0f };		//! 回るひし形の中心。
	const float fSpinnerSize_ = 22.0f;							//! 回るひし形の大きさ。
	const Vector4 vSpinnerColor_ = { 1.0f, 0.85f, 0.3f, 1.0f };	//! 回るひし形の色(ライブの見出しと同じ黄)。
	const float fSpinnerSpeed_ = 180.0f;						//! 回るひし形の回る速さ(度/秒)。
	const float fDotSecond_ = 0.4f;								//! 点(. .. ...)が1つ増える間隔。
	const float fTextPulseSpeed_ = 4.0f;						//! 文字の明滅の速さ。
}


namespace nsApp
{
	namespace nsScene
	{
		void LiveTransition::Begin(GameFlow* pGameFlow, EnSceneID enNext, bool bIsStartClosed)
		{
			pGameFlow_ = pGameFlow;
			enNext_ = enNext;
			enStep_ = bIsStartClosed ? EnStep::Change : EnStep::Close;
			fProgress_ = bIsStartClosed ? 1.0f : 0.0f;
			fStepTimer_ = 0.0f;
			fTotalTimer_ = 0.0f;

			stWipe_.Init(sWipeSpritePath_, fScreenWidth_, fScreenHeight_);
			stWipe_.SetPosition(Vector3::Zero);
			stWipe_.SetMulColor(vWipeColor_);
			stWipe_.SetTiling(fWipeTiling_);
			stWipe_.SetProgress(fProgress_);

			stLoadingFont_.SetPosition(vLoadingFontPos_);
			stLoadingFont_.SetScale(fLoadingFontScale_);
			stLoadingFont_.SetColor(vFontColor_);
			stLoadingFont_.SetText(L"NOW LOADING");

			stCountFont_.SetPosition(vCountFontPos_);
			stCountFont_.SetScale(fCountFontScale_);
			stCountFont_.SetColor(vFontColor_);
			stCountFont_.SetText(L"");

			stSpinner_.Init(sWipeSpritePath_, fSpinnerSize_, fSpinnerSize_);
			stSpinner_.SetPosition(vSpinnerPos_);
			stSpinner_.SetMulColor(vSpinnerColor_);
			stSpinner_.Update();
		}


		void LiveTransition::Update()
		{
			const float fDeltaTime = g_gameTime->GetFrameDeltaTime();
			fStepTimer_ += fDeltaTime;
			fTotalTimer_ += fDeltaTime;

			switch (enStep_)
			{
			case EnStep::Close:
				/* 今の画面の上を、ひし形で覆っていく。覆いきったら次のシーンへ。*/
				fProgress_ = (std::min)(1.0f, fStepTimer_ / fCloseSecond_);
				if (fProgress_ >= 1.0f)
				{
					enStep_ = EnStep::Change;
					fStepTimer_ = 0.0f;
				}
				break;

			case EnStep::Change:
				/* 覆いきった状態でシーンを切り替える(前のシーンは GameFlow が消す)。*/
				if (pGameFlow_ != nullptr)
					pGameFlow_->ChangeScene(enNext_);
				enStep_ = EnStep::Load;
				fStepTimer_ = 0.0f;
				break;

			case EnStep::Load:
				/* 次のシーンの読み込みが終わり、最低の表示時間も過ぎたら開く。*/
				if (fStepTimer_ >= fMinLoadSecond_ && IsNextReady())
				{
					enStep_ = EnStep::Open;
					fStepTimer_ = 0.0f;
				}
				break;

			case EnStep::Open:
				/* ひし形を開いて、次のシーンを見せる。開ききったら自分を消す。*/
				fProgress_ = (std::max)(0.0f, 1.0f - fStepTimer_ / fOpenSecond_);
				if (fProgress_ <= 0.0f)
				{
					DeleteGO(this);
					return;
				}
				break;
			}

			stWipe_.SetProgress(fProgress_);
			UpdateLoadingView(fDeltaTime);
		}


		void LiveTransition::Render(RenderContext& rc)
		{
			/* 幕を描き、覆っている間だけローディング表示を重ねる。*/
			stWipe_.Draw(rc);
			if (enStep_ == EnStep::Change || enStep_ == EnStep::Load)
			{
				stSpinner_.Draw(rc);
				stLoadingFont_.Draw(rc);
				stCountFont_.Draw(rc);
			}
		}


		bool LiveTransition::IsNextReady() const
		{
			/* ライブは、踊り手と曲がそろうまで待つ。ほかのシーンは作った時点でそろっている。*/
			if (enNext_ != EnSceneID::WinningLive)
				return true;

			const WinningLiveScene* pLive = FindGO<WinningLiveScene>(WinningLiveScene::sObjectName_);
			return pLive == nullptr || pLive->IsLoadingFinished();
		}


		void LiveTransition::UpdateLoadingView(float fDeltaTime)
		{
			(void)fDeltaTime;

			/* 「NOW LOADING」に点を1つずつ足していき、文字をゆっくり明滅させる(ASCII だけ。フォントに無い文字は落ちる)。*/
			static const wchar_t* aText[] = { L"NOW LOADING", L"NOW LOADING.", L"NOW LOADING..", L"NOW LOADING..." };
			const int iStep = static_cast<int>(fTotalTimer_ / fDotSecond_) % 4;
			stLoadingFont_.SetText(aText[iStep]);
			const float fPulse = 0.75f + 0.25f * sinf(fTotalTimer_ * fTextPulseSpeed_);
			stLoadingFont_.SetColor({ vFontColor_.x, vFontColor_.y, vFontColor_.z, fPulse });

			/* ひし形を回す。*/
			Quaternion qRotation;
			qRotation.SetRotationDegZ(45.0f + fTotalTimer_ * fSpinnerSpeed_);
			stSpinner_.SetRotation(qRotation);
			stSpinner_.Update();

			/* ライブへ入るときは、そろった踊り手の数を出す。*/
			if (enNext_ == EnSceneID::WinningLive && enStep_ == EnStep::Load)
			{
				const WinningLiveScene* pLive = FindGO<WinningLiveScene>(WinningLiveScene::sObjectName_);
				if (pLive != nullptr)
				{
					wchar_t aCount[64] = {};
					swprintf_s(aCount, L"DANCERS  %d / %d", pLive->GetReadyCount(), pLive->GetDancerCount());
					stCountFont_.SetText(aCount);
				}
			}
		}
	}
}
