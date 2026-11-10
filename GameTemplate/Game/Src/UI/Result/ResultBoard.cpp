#include "stdafx.h"
#include "ResultBoard.h"
#include <cmath>
#include <cstdio>

namespace
{
	const char* sWhiteSpritePath_ = "Assets/sprite/white.dds";	//! 幕や板に使う白い画像(色を掛けて使う)。

	/* 板の大きさと位置。画面中央が原点で、上が +Y。*/
	const float fScreenWidth_ = 1920.0f;					//! 幕の幅(画面いっぱい)。
	const float fScreenHeight_ = 1080.0f;					//! 幕の高さ。
	const Vector3 vPanelPos_ = { 0.0f, 30.0f, 0.0f };		//! 板の中心。
	const float fPanelWidth_ = 1000.0f;						//! 板の幅。
	const float fPanelHeight_ = 520.0f;						//! 板の高さ。
	const Vector3 vHeaderBandPos_ = { 0.0f, 245.0f, 0.0f };	//! 見出しの帯の中心(板の上端に合わせる)。
	const float fHeaderBandHeight_ = 90.0f;					//! 見出しの帯の高さ。
	const Vector3 vDividerPos_ = { 0.0f, -95.0f, 0.0f };	//! 合計の上に引く線の中心。
	const float fDividerWidth_ = 880.0f;					//! 線の幅。
	const float fDividerHeight_ = 3.0f;						//! 線の太さ。

	/* 文字の位置。文字は左上が基準。*/
	const float fLeftX_ = -440.0f;							//! 項目名の左端。
	const float fRecordRightX_ = 120.0f;					//! 記録の列の右端。
	const float fPointRightX_ = 440.0f;						//! 点の列の右端。
	const Vector3 vHeadlinePos_ = { -460.0f, 275.0f, 0.0f };	//! 見出しの左上。
	const float fSubHeadlineTopY_ = 262.0f;					//! 見出しに添える文字の上端。
	const float fColumnTopY_ = 180.0f;						//! 列の見出しの上端。
	const float fFirstRowTopY_ = 125.0f;					//! 1行目の上端。
	const float fRowSpacing_ = 70.0f;						//! 行の間隔。
	const float fScoreTopY_ = -115.0f;						//! 合計の上端。
	const float fGuideTopY_ = -265.0f;						//! 操作ガイドの上端(板の下)。

	/* 文字の大きさ。*/
	const float fHeadlineScale_ = 1.4f;						//! 見出し。
	const float fSubHeadlineScale_ = 0.7f;					//! 見出しに添える文字。
	const float fColumnScale_ = 0.7f;						//! 列の見出し。
	const float fRowScale_ = 1.2f;							//! 集計の行。
	const float fScoreScale_ = 1.8f;						//! 合計。
	const float fGuideScale_ = 0.9f;						//! 操作ガイド。

	/* 色。RGBA。※FontRender は描くたびに色へ透明度を掛けて書き戻すので、文字の透明度は 1 のままにする。*/
	const Vector4 vBackdropColor_ = { 0.02f, 0.02f, 0.025f, 1.0f };	//! 画面全体の幕。
	const Vector4 vPanelColor_ = { 0.09f, 0.09f, 0.1f, 0.95f };		//! 板。
	const Vector4 vWinBandColor_ = { 0.16f, 0.36f, 0.18f, 1.0f };	//! クリアしたときの見出しの帯(くすんだ緑)。
	const Vector4 vLoseBandColor_ = { 0.5f, 0.06f, 0.06f, 1.0f };	//! 倒れたときの見出しの帯(暗い赤)。
	const Vector4 vDividerColor_ = { 0.85f, 0.82f, 0.78f, 1.0f };	//! 合計の上の線(くすんだ白)。
	const Vector4 vTextColor_ = { 0.9f, 0.88f, 0.85f, 1.0f };		//! 通常の文字。
	const Vector4 vDimTextColor_ = { 0.55f, 0.55f, 0.55f, 1.0f };	//! 列の見出しなど、控えめな文字。
	const Vector4 vPointColor_ = { 0.75f, 0.9f, 0.75f, 1.0f };		//! 点の列(薄緑)。
	const Vector4 vScoreColor_ = { 1.0f, 0.85f, 0.3f, 1.0f };		//! 合計(黄)。

	/* 数え上げの間合い(秒)。本家のラウンド集計のように、上の行から順に出していく。*/
	const float fFirstRowDelay_ = 0.4f;		//! 画面が出てから1行目を出すまで。
	const float fRowInterval_ = 0.45f;		//! 行と行の間。
	const float fRowCountTime_ = 0.6f;		//! 1行の数を数え上げるのにかける時間。
	const float fScoreDelay_ = 0.3f;		//! 最後の行を出してから合計を出すまで。
	const float fScoreCountTime_ = 1.0f;	//! 合計を数え上げるのにかける時間。
	const float fGuideBlinkSpeed_ = 4.0f;	//! 数え上げ後のガイドが点滅する速さ。
	const float fGuideBlinkCut_ = -0.3f;	//! sin がこれを下回る間はガイドを消す(消えている時間を短めにする)。

	const int iSecondsPerMinute_ = 60;		//! 分と秒に分けるための値。

	const float fLastRowStartTime_ = fFirstRowDelay_ + fRowInterval_ * 2.0f;					//! 3行目(最後の行)を出し始める時刻(秒)。
	const float fScoreStartTime_ = fLastRowStartTime_ + fRowCountTime_ + fScoreDelay_;			//! 合計を出し始める時刻(秒)。
	const float fTallyEndTime_ = fScoreStartTime_ + fScoreCountTime_;							//! 数え上げが終わる時刻(秒)。


	/**
	 * @brief 白い画像を、指定した色・大きさで用意する。
	 * @param stSprite 用意するスプライト。
	 * @param vPos 中心の位置。
	 * @param fWidth 幅。
	 * @param fHeight 高さ。
	 * @param vColor 色。
	 */
	void SetupPlate(SpriteRender& stSprite, const Vector3& vPos, float fWidth, float fHeight, const Vector4& vColor)
	{
		stSprite.Init(sWhiteSpritePath_, fWidth, fHeight);
		stSprite.SetPosition(vPos);
		stSprite.SetMulColor(vColor);
		stSprite.Update();
	}


	/**
	 * @brief 文字の大きさと色をまとめて設定する。
	 * @param stFont 設定する文字。
	 * @param fScale 大きさ。
	 * @param vColor 色。
	 */
	void SetupFont(FontRender& stFont, float fScale, const Vector4& vColor)
	{
		stFont.SetScale(fScale);
		stFont.SetColor(vColor);
	}
}

namespace nsApp
{
	namespace nsUI
	{
		void ResultBoard::Init(int iKillCount, float fClearTime, bool bWon, const nsRule::MatchScore& stScore)
		{
			iKillCount_ = iKillCount;
			fClearTime_ = fClearTime;
			bWon_ = bWon;
			stScore_ = stScore;
			fElapsedTime_ = 0.0f;

			/* 幕・板・帯・線を用意する。*/
			SetupPlate(stBackdropSprite_, Vector3::Zero, fScreenWidth_, fScreenHeight_, vBackdropColor_);
			SetupPlate(stPanelSprite_, vPanelPos_, fPanelWidth_, fPanelHeight_, vPanelColor_);
			SetupPlate(stHeaderBandSprite_, vHeaderBandPos_, fPanelWidth_, fHeaderBandHeight_, bWon_ ? vWinBandColor_ : vLoseBandColor_);
			SetupPlate(stDividerSprite_, vDividerPos_, fDividerWidth_, fDividerHeight_, vDividerColor_);

			/* 見出し。本家と同じく、着いたか倒れたかを大きく出す。*/
			SetupFont(stHeadlineFont_, fHeadlineScale_, vTextColor_);
			stHeadlineFont_.SetText(bWon_ ? L"SAFE ROOM REACHED" : L"YOU DIED");
			stHeadlineFont_.SetPosition(vHeadlinePos_);

			SetupFont(stSubHeadlineFont_, fSubHeadlineScale_, vTextColor_);
			stSubHeadlineFont_.SetText(L"ROUND SUMMARY");
			AlignRight(stSubHeadlineFont_, fPointRightX_, fSubHeadlineTopY_);

			/* 列の見出し。*/
			SetupFont(stRecordColumnFont_, fColumnScale_, vDimTextColor_);
			stRecordColumnFont_.SetText(L"RECORD");
			AlignRight(stRecordColumnFont_, fRecordRightX_, fColumnTopY_);

			SetupFont(stPointColumnFont_, fColumnScale_, vDimTextColor_);
			stPointColumnFont_.SetText(L"POINTS");
			AlignRight(stPointColumnFont_, fPointRightX_, fColumnTopY_);

			/* 各行の項目名。数値は数え上げに合わせて RefreshTexts で作る。*/
			const wchar_t* pLabels[iRowNum_] =
			{
				L"ZOMBIES KILLED",
				bWon_ ? L"CLEAR TIME" : L"TIME SURVIVED",
				L"SAFE ROOM BONUS",
			};
			for (int i = 0; i < iRowNum_; i++)
			{
				const float fTopY = fFirstRowTopY_ - fRowSpacing_ * static_cast<float>(i);

				SetupFont(stRows_[i].stLabelFont_, fRowScale_, vTextColor_);
				stRows_[i].stLabelFont_.SetText(pLabels[i]);
				stRows_[i].stLabelFont_.SetPosition(Vector3(fLeftX_, fTopY, 0.0f));

				SetupFont(stRows_[i].stRecordFont_, fRowScale_, vTextColor_);
				SetupFont(stRows_[i].stPointFont_, fRowScale_, vPointColor_);
			}

			/* 合計。*/
			SetupFont(stScoreLabelFont_, fScoreScale_, vTextColor_);
			stScoreLabelFont_.SetText(L"SCORE");
			stScoreLabelFont_.SetPosition(Vector3(fLeftX_, fScoreTopY_, 0.0f));

			SetupFont(stScoreValueFont_, fScoreScale_, vScoreColor_);

			/* 操作ガイド。*/
			SetupFont(stGuideFont_, fGuideScale_, vTextColor_);

			RefreshTexts();
		}


		void ResultBoard::Update(float fDeltaTime)
		{
			/* 数え上げを進めて、文字を作り直す。*/
			fElapsedTime_ += fDeltaTime;
			RefreshTexts();
		}


		void ResultBoard::Draw(RenderContext& rc)
		{
			/* 奥から順に、幕・板・帯・線を描く。*/
			stBackdropSprite_.Draw(rc);
			stPanelSprite_.Draw(rc);
			stHeaderBandSprite_.Draw(rc);

			/* 見出しと列の見出し。*/
			stHeadlineFont_.Draw(rc);
			stSubHeadlineFont_.Draw(rc);
			stRecordColumnFont_.Draw(rc);
			stPointColumnFont_.Draw(rc);

			/* 集計の行は、出す時刻になったものだけ描く。*/
			for (int i = 0; i < iRowNum_; i++)
			{
				if (CalcProgress(fFirstRowDelay_ + fRowInterval_ * static_cast<float>(i), fRowCountTime_) < 0.0f)
					continue;

				stRows_[i].stLabelFont_.Draw(rc);
				stRows_[i].stRecordFont_.Draw(rc);
				stRows_[i].stPointFont_.Draw(rc);
			}

			/* 合計は、最後の行を出し終えてから描く。*/
			if (CalcProgress(fScoreStartTime_, fScoreCountTime_) >= 0.0f)
			{
				stDividerSprite_.Draw(rc);
				stScoreLabelFont_.Draw(rc);
				stScoreValueFont_.Draw(rc);
			}

			/* 数え上げ後のガイドは点滅させる。数え上げ中は飛ばせることを常に出しておく。*/
			if (!IsTallyFinished() || sinf(fElapsedTime_ * fGuideBlinkSpeed_) > fGuideBlinkCut_)
				stGuideFont_.Draw(rc);
		}


		void ResultBoard::SkipTally()
		{
			/* 数え上げの終わりまで時間を進める。*/
			if (fElapsedTime_ < fTallyEndTime_)
				fElapsedTime_ = fTallyEndTime_;

			RefreshTexts();
		}


		bool ResultBoard::IsTallyFinished() const
		{
			return fElapsedTime_ >= fTallyEndTime_;
		}


		float ResultBoard::CalcProgress(float fStartTime, float fCountTime) const
		{
			/* まだ出す時刻になっていない。*/
			if (fElapsedTime_ < fStartTime)
				return -1.0f;

			const float fProgress = (fElapsedTime_ - fStartTime) / fCountTime;
			return (fProgress < 1.0f) ? fProgress : 1.0f;
		}


		void ResultBoard::RefreshTexts()
		{
			wchar_t wcText[64];

			/* 各行の進み具合(まだ出ていない行は0として数を作っておく)。*/
			float fRowProgress[iRowNum_];
			for (int i = 0; i < iRowNum_; i++)
			{
				const float fProgress = CalcProgress(fFirstRowDelay_ + fRowInterval_ * static_cast<float>(i), fRowCountTime_);
				fRowProgress[i] = (fProgress > 0.0f) ? fProgress : 0.0f;
			}

			const int iKill = static_cast<int>(EnRow::Kill);
			const int iTime = static_cast<int>(EnRow::Time);
			const int iClear = static_cast<int>(EnRow::Clear);

			/* 撃破数。*/
			swprintf_s(wcText, L"%d", static_cast<int>(static_cast<float>(iKillCount_) * fRowProgress[iKill]));
			stRows_[iKill].stRecordFont_.SetText(wcText);
			swprintf_s(wcText, L"+%d", static_cast<int>(static_cast<float>(stScore_.iKillScore_) * fRowProgress[iKill]));
			stRows_[iKill].stPointFont_.SetText(wcText);

			/* かかった時間。分:秒で出す。*/
			const int iShownSeconds = static_cast<int>(fClearTime_ * fRowProgress[iTime]);
			swprintf_s(wcText, L"%d:%02d", iShownSeconds / iSecondsPerMinute_, iShownSeconds % iSecondsPerMinute_);
			stRows_[iTime].stRecordFont_.SetText(wcText);
			swprintf_s(wcText, L"+%d", static_cast<int>(static_cast<float>(stScore_.iTimeBonus_) * fRowProgress[iTime]));
			stRows_[iTime].stPointFont_.SetText(wcText);

			/* セーフルーム到達。*/
			stRows_[iClear].stRecordFont_.SetText(bWon_ ? L"YES" : L"NO");
			swprintf_s(wcText, L"+%d", static_cast<int>(static_cast<float>(stScore_.iClearBonus_) * fRowProgress[iClear]));
			stRows_[iClear].stPointFont_.SetText(wcText);

			/* 数が変わると幅も変わるので、毎回右端をそろえ直す。*/
			for (int i = 0; i < iRowNum_; i++)
			{
				const float fTopY = fFirstRowTopY_ - fRowSpacing_ * static_cast<float>(i);
				AlignRight(stRows_[i].stRecordFont_, fRecordRightX_, fTopY);
				AlignRight(stRows_[i].stPointFont_, fPointRightX_, fTopY);
			}

			/* 合計。*/
			float fScoreProgress = CalcProgress(fScoreStartTime_, fScoreCountTime_);
			if (fScoreProgress < 0.0f)
				fScoreProgress = 0.0f;

			swprintf_s(wcText, L"%d", static_cast<int>(static_cast<float>(stScore_.iTotalScore_) * fScoreProgress));
			stScoreValueFont_.SetText(wcText);
			AlignRight(stScoreValueFont_, fPointRightX_, fScoreTopY_);

			/* 操作ガイド。数え上げ中は飛ばせることを、終わったら先へ進めることを出す。中央寄せ。*/
			stGuideFont_.SetText(IsTallyFinished() ? L"PRESS ENTER TO CONTINUE" : L"PRESS ENTER TO SKIP");
			stGuideFont_.SetPosition(Vector3(-stGuideFont_.MeasureText().x * 0.5f, fGuideTopY_, 0.0f));
		}


		void ResultBoard::AlignRight(FontRender& stFont, float fRightX, float fTopY)
		{
			/* 文字の幅を測って、右端が fRightX に来るよう左上をずらす。*/
			const float fWidth = stFont.MeasureText().x;
			stFont.SetPosition(Vector3(fRightX - fWidth, fTopY, 0.0f));
		}
	}
}
