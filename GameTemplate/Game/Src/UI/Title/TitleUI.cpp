#include "stdafx.h"
#include "TitleUI.h"
#include "Src/InputObserver.h"
#include "Src/System/AnyKeyInput.h"
#include "Src/Input/MenuRawInput.h"
#include "Src/Sound/SoundManager.h"
#include "Src/Debug/MenuSmokeTest.h"
#include "Src/UI/Title/TitleShared.h"
#include "Src/UI/Title/TitleStage.h"
#include "Src/UI/Option/OptionUI.h"


namespace
{
	/*
	 * 背景の画像。1枚目と2枚目で同じものを敷く。
	 * モデルより奥に描くので(BackgroundSprite)、2枚目でもモデルが画像に隠れない。
	 * 画像(2752x1536)はほぼ16:9なので、画面いっぱいに伸ばしてもつぶれない。
	 * 左に立ち絵、右寄りにロゴ(その下に交差した2丁の銃)、右下に一人称の銃が描かれている。
	 */
	const char* sBackgroundImagePath_ = "Assets/image/title/Title.DDS";	//! 背景の画像のパス。
	const float fBackgroundWidth_ = 1920.0f;					//! 背景の表示幅(画面いっぱい)。
	const float fBackgroundHeight_ = 1080.0f;					//! 背景の表示高さ(画面いっぱい)。
	const Vector4 vBackgroundTitleColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };	//! 1枚目の背景に掛ける色。画像のまま出す。
	const Vector4 vBackgroundMenuColor_ = { 0.55f, 0.55f, 0.58f, 1.0f };	//! 2枚目の背景に掛ける色。メニューの文字とモデルが浮くよう少し暗くする。

	/*
	 * PRESS ANY KEY は、ロゴの下(交差した2丁の銃のすぐ下)に置く。
	 * 画面の真ん中に置くと、背景の立ち絵のスカートと右下の一人称の銃の間に挟まって読みにくい。
	 * 位置は背景の画像を1920x1080へ伸ばしたときの座標(中心が原点、上が正)で測ったもの。
	 * 右下の一人称の銃にかからないよう、ロゴの中心(x=260 あたり)より少し左へ寄せている。
	 */
	const float fPressAnyKeyCenterX_ = 230.0f;					//! PRESS ANY KEY の横の中心。
	const float fPressAnyKeyPositionY_ = -215.0f;				//! PRESS ANY KEY の縦の位置(文字の上端)。
	const float fPressAnyKeyScale_ = 1.1f;						//! PRESS ANY KEY の大きさ。
	const float fBlinkCycle_ = 1.4f;							//! 点滅の周期(秒)。
	const float fBlinkMinAlpha_ = 0.25f;						//! 点滅で一番薄くなるときの濃さ。
	const float fBlinkMaxAlpha_ = 1.0f;							//! 点滅で一番濃くなるときの濃さ。
	const float fPulseCenter_ = 0.5f;							//! sin波を0〜1へ均すための中心と振れ幅。

	/* 2枚目(メニュー)の配置。右に立つモデルとぶつからないよう、左下へ寄せる。*/
	const float fMenuLeft_ = -790.0f;							//! メニューの文字の左端。
	const float fMenuTopPositionY_ = -146.0f;					//! メニュー1行目の縦の位置。
	const float fMenuLineHeight_ = 58.0f;						//! メニューの行間。
	const float fMenuFontScale_ = 1.0f;							//! メニューの文字の大きさ。

	/* 選んでいる行に敷く帯。どこを選んでいるかを色だけに頼らずに示す。*/
	const char* sWhiteSpritePath_ = "Assets/sprite/white.dds";	//! 帯に使う白い画像(色を掛けて使う)。
	const float fMenuBarWidth_ = 700.0f;						//! 帯の幅。
	const float fMenuBarHeight_ = 50.0f;						//! 帯の高さ。
	const float fMenuBarLeft_ = -820.0f;						//! 帯の左端。文字より少し外へ出す。
	const Vector2 vMenuBarPivotLeft_ = { 0.0f, 0.5f };			//! 帯の基準点を左端に置く。

	/* クレジットは下の中央、バージョンは右下。どちらもメニューの画面でだけ出す。*/
	const float fCreditPositionY_ = -470.0f;					//! クレジットの縦の位置。
	const float fVersionPositionY_ = -470.0f;					//! バージョンの縦の位置。
	const float fVersionRight_ = 890.0f;						//! バージョンの文字の右端。
	const float fCornerFontScale_ = 0.7f;						//! 下に出す小さい文字の大きさ。

	const float fIdleTimeToDemo_ = 30.0f;						//! 何も押されないままこの時間(秒)が過ぎたら、動画を流す。

	/*
	 * 画面に出す文字。
	 * ※フォントに無い文字を渡すと SpriteFont が例外を投げて落ちる。
	 *   ほかの画面と同じくASCIIにそろえておくこと。
	 */
	const wchar_t* PRESS_KEYBOARD = L"PRESS ANY KEY";		//! 最初の画面に出す案内。
	const wchar_t* PRESS_BUTTON = L"PRESS ANY BUTTON";		//! 最初の画面に出す案内。

	const wchar_t* aMenuText_[] = { L"START", L"OPTION", L"GITHUB", L"END" };	//! メニューの各行。
	const wchar_t* sCreditText_ = L"(C) 2026 Departed Soultaker";	//! クレジット。@todo 連名の表記が決まったら差し替える。
	const wchar_t* sVersionText_ = L"Ver 1.1.1";				//! バージョン。@todo 提出や配布のたびに更新する。

	/* メニューの行と行き先の対応。行の並びと同じ順に書くこと。*/
	const nsApp::nsUI::EnTitleCommand aMenuCommand_[] =
	{
		nsApp::nsUI::EnTitleCommand::StartGame,		//! START。
		nsApp::nsUI::EnTitleCommand::Option,		//! OPTION。
		nsApp::nsUI::EnTitleCommand::OpenGitHub,	//! GITHUB。
		nsApp::nsUI::EnTitleCommand::ExitGame,		//! END。
	};

	static_assert(sizeof(aMenuText_) / sizeof(aMenuText_[0]) == nsApp::nsUI::TitleUI::iMenuCount_, "メニューの行数と文字の数を合わせること。");
	static_assert(sizeof(aMenuCommand_) / sizeof(aMenuCommand_[0]) == nsApp::nsUI::TitleUI::iMenuCount_, "メニューの行数と行き先の数を合わせること。");

	/* 表示に使う色。RGBA。*/
	const Vector4 vWhiteColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };			//! PRESS ANY KEY の白。
	const Vector4 vMenuNormalColor_ = { 0.88f, 0.88f, 0.90f, 1.0f };	//! 選んでいない行の白。
	const Vector4 vMenuSelectedColor_ = { 0.10f, 0.10f, 0.12f, 1.0f };	//! 選んでいる行の黒。明るい帯の上に乗せる。
	const Vector4 vMenuBarColor_ = { 0.92f, 0.92f, 0.95f, 0.82f };		//! 選んでいる行に敷く帯の白。
	const Vector4 vCornerColor_ = { 0.80f, 0.80f, 0.82f, 1.0f };		//! クレジットとバージョンの灰。


	/**
	 * @brief 文字の横の中心を決めて置く。
	 * @param stFont 位置を決める文字。文字と大きさを入れてから呼ぶこと。
	 * @param fCenterX 横の中心。0 なら画面の横中央。
	 * @param fPositionY 縦の位置。
	 * @details FontRender の位置は文字の左上なので、実寸の半分だけ左へずらすと中心に来る。
	 */
	void SetCenterPosition(FontRender& stFont, float fCenterX, float fPositionY)
	{
		const Vector2 vSize = stFont.MeasureText();
		stFont.SetPosition({ fCenterX - vSize.x * 0.5f, fPositionY, 0.0f });
	}

	/**
	 * @brief 文字の右端をそろえて置く。
	 * @param stFont 位置を決める文字。文字と大きさを入れてから呼ぶこと。
	 * @param fRight 右端の位置。
	 * @param fPositionY 縦の位置。
	 */
	void SetRightPosition(FontRender& stFont, float fRight, float fPositionY)
	{
		const Vector2 vSize = stFont.MeasureText();
		stFont.SetPosition({ fRight - vSize.x, fPositionY, 0.0f });
	}
}


namespace nsApp
{
	namespace nsUI
	{
		bool TitleUI::Start()
		{
			/* 画面いっぱいの背景を用意する。1枚目は画像のまま出す。*/
			stBackgroundSprite_.Init(sBackgroundImagePath_, fBackgroundWidth_, fBackgroundHeight_);
			stBackgroundSprite_.SetMulColor(vBackgroundTitleColor_);

			/* PRESS ANY KEY を用意する。濃さは毎フレーム入れ直すので、ここでは位置と大きさだけ決める。*/
			stPressAnyKeyFont_.SetScale(fPressAnyKeyScale_);
			stPressAnyKeyFont_.SetColor(vWhiteColor_);
			pressAnyGuide_.SetTexts(PRESS_KEYBOARD, PRESS_BUTTON);
			pLastPressGuideText_ = pressAnyGuide_.GetText();
			stPressAnyKeyFont_.SetText(pLastPressGuideText_);
			SetCenterPosition(stPressAnyKeyFont_, fPressAnyKeyCenterX_, fPressAnyKeyPositionY_);

			/* メニューの各行を、左端をそろえて上から行間ぶんずつ下げて並べる。*/
			for (int iIndex = 0; iIndex < iMenuCount_; iIndex++)
			{
				aMenuFont_[iIndex].SetPosition({ fMenuLeft_, fMenuTopPositionY_ - fMenuLineHeight_ * iIndex, 0.0f });
				aMenuFont_[iIndex].SetScale(fMenuFontScale_);
				aMenuFont_[iIndex].SetColor(vMenuNormalColor_);
				aMenuFont_[iIndex].SetText(aMenuText_[iIndex]);
			}

			/* 帯を行の高さに合わせるため、文字の実寸を控えておく。*/
			fMenuTextHeight_ = aMenuFont_[0].MeasureText().y;

			/* 選んでいる行に敷く帯を用意する。*/
			stMenuBarSprite_.Init(sWhiteSpritePath_, fMenuBarWidth_, fMenuBarHeight_);
			stMenuBarSprite_.SetPivot(vMenuBarPivotLeft_);
			stMenuBarSprite_.SetMulColor(vMenuBarColor_);

			/* クレジットは下の中央、バージョンは右下に置く。*/
			stCreditFont_.SetScale(fCornerFontScale_);
			stCreditFont_.SetColor(vCornerColor_);
			stCreditFont_.SetText(sCreditText_);
			SetCenterPosition(stCreditFont_, 0.0f, fCreditPositionY_);

			stVersionFont_.SetScale(fCornerFontScale_);
			stVersionFont_.SetColor(vCornerColor_);
			stVersionFont_.SetText(sVersionText_);
			SetRightPosition(stVersionFont_, fVersionRight_, fVersionPositionY_);

			/* 動画スキップ直後の押しっぱなしを「押した瞬間」と見ないよう今の状態を控える。*/
			bWasAnyKeyPress_ = nsSystem::IsAnyKeyPress();
			RefreshMenuColor();
			UpdateMenuCursor();

			/* メニューシーンから開くときは、最初からメニュー段階にする。*/
			if (bOpenAsMenu_)
				EnterMenuPhase();

			return true;
		}


		void TitleUI::Update()
		{
			const float fDeltaTime = g_gameTime->GetFrameDeltaTime();

			/* 点滅は入力を受けない間も止めない。*/
			fBlinkTimer_ += fDeltaTime;
			UpdateBlink();

			/* キーボード or パッドのどちらかが押されていれば「何か押された」。*/
			const bool bIsAnyKeyPress = IsAnyInputPressed();

			/* 押した瞬間かどうかは、入力を受けない間も調べておく。動画を飛ばす判定に TitleScene が使う。*/
			bIsAnyKeyTrigger_ = bIsAnyKeyPress && !bWasAnyKeyPress_;

			/* PauseUI と同じ PollSimple。キー／パッドの was を分け、PRESS ANY KEY 中も追従させる。*/
			nsUI::MenuEdge edges;
			nsUI::nsMenuRawInput::PollSimpleMenuEdges(wasKeyUp_, wasKeyDown_, wasKeyEnter_, wasKeyEsc_, wasPadUp_, wasPadDown_, wasPadA_, wasPadB_, edges);

			if (!bIsInputActive_)
			{
				/* 入力停止中。was は上の Poll で更新済み。*/
			}
			else if (bIsMenuPhase_)
				ApplyMenuEdges(edges);
			else if (fInputGuardTimer_ < fInputGuardTime_)
				fInputGuardTimer_ += fDeltaTime;
			else
			{
				UpdateAnyKeyPhase(bIsAnyKeyPress);

				/* 入場と同フレームの上下も拾う。決定だけは開きキーと重なりやすいので入場フレームでは無視する。*/
				if (bIsMenuPhase_)
				{
					MenuEdge moveOnly = edges;
					moveOnly.enter = false;
					moveOnly.cancel = false;
					ApplyMenuEdges(moveOnly);
				}
			}

			/* メニューの色・帯は選択が変わったときだけ更新する（ApplyMenuEdges / EnterMenuPhase / Start）。*/

			/* 操作の無い時間を数え、長く放っておかれたら動画を流す。*/
			UpdateIdle(bIsAnyKeyPress, fDeltaTime);

			/* 次フレームの判定用に今の状態を残す。*/
			bWasAnyKeyPress_ = bIsAnyKeyPress;

			/* 実入力経路の自動検証（合否は menu_smoke_result.txt）。*/
			if (nsDebug::IsMenuSmokeTest())
				smokeTestRunner_.Update(*this);
		}


		void TitleUI::Render(RenderContext& rc)
		{
			/* 動画を流している間は何も描かない。*/
			if (!bIsVisible_)
				return;

			/* 背景はどちらの段階でも敷く。モデルより奥に描かれるので、2枚目でもモデルは隠れない。*/
			stBackgroundSprite_.Draw(rc);

			/* 1枚目は、背景の上に案内だけを出す。*/
			if (!bIsMenuPhase_)
			{
				stPressAnyKeyFont_.Draw(rc);
				return;
			}

			/* 2枚目は、帯を先に描いてその上にメニューの文字を重ねる。*/
			stMenuBarSprite_.Draw(rc);

			for (int iIndex = 0; iIndex < iMenuCount_; iIndex++)
				aMenuFont_[iIndex].Draw(rc);

			/* クレジットとバージョンもメニューの画面でだけ出す。*/
			stCreditFont_.Draw(rc);
			stVersionFont_.Draw(rc);
		}


		EnTitleCommand TitleUI::PopDecidedCommand()
		{
			/* 同じ行き先を二度実行しないよう、取り出したら未決定へ戻す。*/
			const EnTitleCommand enCommand = enDecidedCommand_;
			enDecidedCommand_ = EnTitleCommand::None;
			return enCommand;
		}


		void TitleUI::SetInputActive(bool bIsActive, bool bResetGuard)
		{
			bIsInputActive_ = bIsActive;

			/* 受け付けを再開した直後は、閉じるのに使ったキーで決定しないよう猶予を入れ直す。*/
			if (bResetGuard)
				fInputGuardTimer_ = 0.0f;
			else if (bIsActive)
				fInputGuardTimer_ = fInputGuardTime_;
		}


		void TitleUI::ResumeAfterInGame()
		{
			/* 本編破棄後に即操作できるよう、猶予なしで PRESS ANY KEY へ戻す。*/
			Activate();
			ResetToPressAnyKey();
			SetVisible(true);
			SetInputActive(true, false);
			bWasAnyKeyPress_ = IsAnyInputPressed();
		}


		void TitleUI::ResetToPressAnyKey()
		{
			/* PRESS ANY KEY の画面へ戻し、一番上の行から選び直せるようにしておく。*/
			bIsMenuPhase_ = false;
			iSelectedIndex_ = 0;
			fBlinkTimer_ = 0.0f;
			fIdleTimer_ = 0.0f;
			enDecidedCommand_ = EnTitleCommand::None;

			/* 背景を1枚目の明るさへ戻す。*/
			stBackgroundSprite_.SetMulColor(vBackgroundTitleColor_);

			/* 入力を受け付けるかどうかは、呼び出し側の判断に任せる。*/
			bWasAnyKeyPress_ = IsAnyInputPressed();
			fInputGuardTimer_ = 0.0f;
		}


		bool TitleUI::IsAnyInputPressed() const
		{
			/* パッド左スティックをメニュー方向へ読む。*/
			bool stickUp = false;
			bool stickDown = false;
			bool stickLeft = false;
			bool stickRight = false;
			nsUI::nsMenuRawInput::ReadPadStickMenu(stickUp, stickDown, stickLeft, stickRight);

			/* キーボード or パッド or スティックのいずれかが押されていれば true。*/
			const bool keyAny = nsSystem::IsAnyKeyPress();
			const bool padAny = (g_pad[0] != nullptr) && g_pad[0]->IsPressAnyKey();
			const bool stickAny = stickUp || stickDown || stickLeft || stickRight;
			return keyAny || padAny || stickAny;
		}


		void TitleUI::UpdateIdle(bool bIsAnyKeyPress, float fDeltaTime)
		{
			/* メニュー中はデモへ飛ばない。*/
			if (bIsMenuPhase_)
				return;

			/* 入力停止中・何か押されている間は数え直す。*/
			if (!bIsInputActive_ || bIsAnyKeyPress)
			{
				fIdleTimer_ = 0.0f;
				return;
			}

			fIdleTimer_ += fDeltaTime;
			if (fIdleTimer_ < fIdleTimeToDemo_)
				return;

			/* 一定時間何も押されなかったので、動画を流す。ほかの行き先が先に決まっていれば、そちらを優先する。*/
			fIdleTimer_ = 0.0f;
			if (enDecidedCommand_ == EnTitleCommand::None)
				enDecidedCommand_ = EnTitleCommand::PlayDemo;
		}


		void TitleUI::UpdateBlink()
		{
			/* メニューへ移ったあとは点滅する文字を出さないので、濃さも動かさない。*/
			if (bIsMenuPhase_)
				return;

			/* sin波を0〜1へ均して濃さを毎フレーム入れ直す。*/
			const float fPulse = sinf(fBlinkTimer_ * Math::PI2 / fBlinkCycle_) * fPulseCenter_ + fPulseCenter_;
			const float fAlpha = fBlinkMinAlpha_ + (fBlinkMaxAlpha_ - fBlinkMinAlpha_) * fPulse;
			stPressAnyKeyFont_.SetColor({ vWhiteColor_.x, vWhiteColor_.y, vWhiteColor_.z, fAlpha });

			/* 文言が変わったフレームだけ SetText と中央揃え（MeasureText）をやり直す。*/
			const wchar_t* pCurrentText = pressAnyGuide_.GetText();
			if (pCurrentText != pLastPressGuideText_)
			{
				pLastPressGuideText_ = pCurrentText;
				stPressAnyKeyFont_.SetText(pCurrentText);
				SetCenterPosition(stPressAnyKeyFont_, fPressAnyKeyCenterX_, fPressAnyKeyPositionY_);
			}
		}


		void TitleUI::UpdateAnyKeyPhase(bool bIsAnyKeyPress)
		{
			/* 押したフレームでメニュー表示＋入力開始まで完了させる。MenuScene への切替はしない。*/
			if (bIsAnyKeyPress && !bWasAnyKeyPress_)
			{
				PlaySystemSE(enSoundKind_OpenMenu);
				EnterMenuPhase();
			}
		}


		void TitleUI::ApplyMenuEdges(const MenuEdge& edges)
		{
			const int iPrevIndex = iSelectedIndex_;

			if (edges.up && iSelectedIndex_ > 0)
			{
				iSelectedIndex_--;
				PlaySystemSE(enSoundKind_MoveCursor);
			}

			if (edges.down && iSelectedIndex_ < iMenuCount_ - 1)
			{
				iSelectedIndex_++;
				PlaySystemSE(enSoundKind_MoveCursor);
			}

			if (edges.enter)
			{
				PlaySystemSE(enSoundKind_Decision);
				enDecidedCommand_ = aMenuCommand_[iSelectedIndex_];
			}

			/* 選択行が変わったときだけ色と帯を更新する。*/
			if (iSelectedIndex_ != iPrevIndex)
			{
				RefreshMenuColor();
				UpdateMenuCursor();
			}
		}


		void TitleUI::EnterMenuPhase()
		{
			/* メニューを出す段階へ移り、一番上の行から選ばせる。*/
			bIsMenuPhase_ = true;
			iSelectedIndex_ = 0;

			/* メニューの文字とモデルが浮くよう、背景を少し暗くする。*/
			stBackgroundSprite_.SetMulColor(vBackgroundMenuColor_);

			/* オプション表示中は立ち絵を出さない。それ以外はメニュー入場と同時に出す。*/
			nsUI::OptionUI* pOption = FindGO<nsUI::OptionUI>(nsUI::nsTitleShared::GO_NAME_OPTION_UI);
			const bool bOptionOpen = (pOption != nullptr && pOption->IsOpen());
			nsUI::TitleStage* pStage = FindGO<nsUI::TitleStage>(nsUI::nsTitleShared::GO_NAME_TITLE_STAGE);
			if (pStage != nullptr)
				pStage->SetVisible(!bOptionOpen);

			/* PollSimple の was は入場前から毎フレーム追従済み。開きキーの食い込みは別 was で落ちる。*/
			fInputGuardTimer_ = fInputGuardTime_;

			RefreshMenuColor();
			UpdateMenuCursor();
		}


		void TitleUI::RefreshMenuColor()
		{
			/* 選んでいる行だけ色を変えて、どこにいるか分かるようにする。*/
			for (int iIndex = 0; iIndex < iMenuCount_; iIndex++)
				aMenuFont_[iIndex].SetColor(iIndex == iSelectedIndex_ ? vMenuSelectedColor_ : vMenuNormalColor_);
		}


		void TitleUI::UpdateMenuCursor()
		{
			/* 帯を選んでいる行の文字高さの中心に合わせる。*/
			const float fRowPositionY = fMenuTopPositionY_ - fMenuLineHeight_ * iSelectedIndex_;
			stMenuBarSprite_.SetPosition({ fMenuBarLeft_, fRowPositionY - fMenuTextHeight_ * 0.5f, 0.0f });
			stMenuBarSprite_.Update();
		}


		void TitleUI::PlaySystemSE(int kind)
		{
			/* SoundManager 経由でSEを1回鳴らす。*/
			SoundManager::Get().PlaySE(kind);
		}
	}
}
