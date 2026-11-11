#include "stdafx.h"
#include "ResultCommandBar.h"
#include "Src/InputObserver.h"
#include <cmath>

namespace
{
	const char* sButtonSpritePath_ = "Assets/sprite/result/pill_button.dds";	//! 丸い板の画像(白。上が明るく下が少し暗い)。色はこちらで掛ける。
	const char* sLiveImagePath_ = "Assets/image/result/WIN.DDS";				//! ウイニングライブのボタンの絵(文字・縁まで描かれている)。WIN.png の余白を切って 600x299 にしたもの。

	/* ボタンの置き方。画面中央が原点で、上が +Y。*/
	const float fButtonWidth_ = 520.0f;							//! 板の幅。
	const float fButtonHeight_ = 120.0f;						//! 板の高さ。
	const float fRimThickness_ = 8.0f;							//! 白い縁の太さ。
	const float fLiveImageWidth_ = 520.0f;						//! ウイニングライブの絵の幅。
	const float fLiveImageHeight_ = 259.0f;						//! ウイニングライブの絵の高さ(元の絵 600x299 の縦横比のまま)。
	const Vector3 vLiveButtonPos_ = { -300.0f, -380.0f, 0.0f };	//! ウイニングライブのボタン(左)の中心。
	const Vector3 vTitleButtonPos_ = { 300.0f, -380.0f, 0.0f };	//! タイトルへのボタン(右)の中心。
	const float fMainTextOffsetY_ = 40.0f;						//! 大きな文字の上端(板の中心から)。
	const float fSubTextOffsetY_ = -10.0f;						//! 小さな文字の上端(板の中心から)。
	const Vector2 vGuidePos_ = { 300.0f, -460.0f };				//! 操作ガイドの位置(横の中央・上端)。左の絵が背高なので、右のボタンの下に置く。
	const float fGuideMinLeftX_ = 0.0f;							//! 操作ガイドの左端の下限。長い文でも左の絵(右端 -40)に重ならないようにする。

	/* 文字の大きさ。*/
	const float fMainTextScale_ = 1.1f;		//! 大きな文字。
	const float fSubTextScale_ = 0.65f;		//! 小さな文字。
	const float fGuideScale_ = 0.75f;		//! 操作ガイド。

	/* 選ばれたボタンの動き。*/
	const float fSelectedScale_ = 1.06f;	//! 選ばれたボタンの大きさ。
	const float fPulseScale_ = 0.02f;		//! 選ばれたボタンが脈打つ幅。
	const float fPulseSpeed_ = 5.0f;		//! 脈打つ速さ。
	const float fIdleBrightness_ = 0.55f;	//! 選ばれていないボタンの明るさ。
	const float fDisabledBrightness_ = 0.3f;	//! 選べない絵のボタンの明るさ(絵は色を差し替えられないので暗くして見せる)。

	/* 色。RGBA。※FontRender は描くたびに色へ透明度を掛けて書き戻すので、文字の透明度は 1 のままにする。*/
	const Vector4 vTitleBodyColor_ = { 0.95f, 0.5f, 0.68f, 1.0f };	//! タイトルへの板(桃色)。
	const Vector4 vDisabledBodyColor_ = { 0.3f, 0.3f, 0.32f, 1.0f };	//! 選べないボタンの板(灰)。
	const Vector4 vRimColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };			//! 白い縁。
	const Vector4 vImageColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };		//! 絵のボタンに掛ける色(そのまま)。
	const Vector4 vTextColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };			//! ボタンの文字(白)。
	const Vector4 vDisabledTextColor_ = { 0.6f, 0.6f, 0.6f, 1.0f };	//! 選べないボタンの文字。
	const Vector4 vGuideColor_ = { 0.75f, 0.75f, 0.75f, 1.0f };		//! 操作ガイド。

	const int iLiveButtonIndex_ = 0;	//! ウイニングライブのボタンの番号。
	const int iTitleButtonIndex_ = 1;	//! タイトルへのボタンの番号。


	/**
	 * @brief 色の明るさだけを変える(透明度はそのまま)。
	 * @param vColor もとの色。
	 * @param fRate 明るさの倍率。
	 * @return 明るさを変えた色。
	 */
	Vector4 ScaleBrightness(const Vector4& vColor, float fRate)
	{
		return Vector4(vColor.x * fRate, vColor.y * fRate, vColor.z * fRate, vColor.w);
	}


	/**
	 * @brief キーが今押されているかを返す。
	 * @param iVirtualKey 仮想キー。
	 * @return 押されていれば true。
	 */
	bool IsKeyDown(int iVirtualKey)
	{
		return (GetAsyncKeyState(iVirtualKey) & 0x8000) != 0;
	}


	/**
	 * @brief 文字を、指定した点を中心に横並びの中央へ置く。
	 * @param stFont 置く文字。
	 * @param fCenterX 中央の X。
	 * @param fTopY 上端の Y。
	 */
	void PlaceCentered(FontRender& stFont, float fCenterX, float fTopY)
	{
		stFont.SetPosition(Vector3(fCenterX - stFont.MeasureText().x * 0.5f, fTopY, 0.0f));
	}
}

namespace nsApp
{
	namespace nsUI
	{
		void ResultCommandBar::Init(bool bCanWinningLive)
		{
			/*
			 * 左にウイニングライブ(絵のボタン)、右にタイトルへ(丸い板のボタン)。
			 * 文字の矢印(← →)はフォントに無く、渡すと落ちるので < > で向きを見せる。
			 */
			SetupImageButton(stButtons_[iLiveButtonIndex_], vLiveButtonPos_, sLiveImagePath_, fLiveImageWidth_, fLiveImageHeight_, bCanWinningLive);
			SetupButton(stButtons_[iTitleButtonIndex_], vTitleButtonPos_, vTitleBodyColor_, L"タイトルへ >", L"RETURN TO TITLE", true);

			/* 勝ったときはライブを、負けたときは選べるタイトルを最初に選んでおく。*/
			iSelectedIndex_ = bCanWinningLive ? iLiveButtonIndex_ : iTitleButtonIndex_;
			enDecidedCommand_ = EnResultCommand::None;
			fPulseTime_ = 0.0f;

			/* 決めたキーをそのまま押し続けていても動かないよう、今の押下を控えておく。*/
			bWasPressLeft_ = IsKeyDown(VK_LEFT);
			bWasPressRight_ = IsKeyDown(VK_RIGHT);
			if (g_mouse != nullptr)
				vPrevMousePos_ = g_mouse->GetSpritePos();

			stGuideFont_.SetScale(fGuideScale_);
			stGuideFont_.SetColor(vGuideColor_);
			stGuideFont_.SetText(bCanWinningLive
				? L"< > で選択    ENTER で決定"
				: L"クリアするとライブが見られます    ENTER で決定");

			/* 右のボタンの下で横中央にそろえる。はみ出して左の絵にかかるときは、左端を下限で止める。*/
			PlaceCentered(stGuideFont_, vGuidePos_.x, vGuidePos_.y);
			if (stGuideFont_.GetPosition().x < fGuideMinLeftX_)
				stGuideFont_.SetPosition(Vector3(fGuideMinLeftX_, vGuidePos_.y, 0.0f));

			for (int i = 0; i < iButtonNum_; i++)
				RefreshButton(stButtons_[i], i == iSelectedIndex_);
		}


		void ResultCommandBar::Update(float fDeltaTime)
		{
			fPulseTime_ += fDeltaTime;

			/* 決まったあとは動かさない。*/
			if (enDecidedCommand_ != EnResultCommand::None)
				return;

			/* 左右キー(押した瞬間だけ)。A/D でも動かせるようにする。*/
			const bool bIsPressLeft = IsKeyDown(VK_LEFT);
			const bool bIsPressRight = IsKeyDown(VK_RIGHT);
			nsData::InputObserver& stInput = nsData::InputObserver::Get();

			if ((bIsPressLeft && !bWasPressLeft_) || stInput.IsTrigger(nsData::EnAction::MoveLeft))
				Select(iLiveButtonIndex_);

			if ((bIsPressRight && !bWasPressRight_) || stInput.IsTrigger(nsData::EnAction::MoveRight))
				Select(iTitleButtonIndex_);

			bWasPressLeft_ = bIsPressLeft;
			bWasPressRight_ = bIsPressRight;

			/* マウス。動かしたときだけ乗ったボタンを選ぶ(止めたマウスがキー操作を邪魔しないように)。*/
			bool bIsClicked = false;
			if (g_mouse != nullptr)
			{
				const Vector2 vMousePos = g_mouse->GetSpritePos();
				const int iHovered = FindHoveredButton();
				const bool bIsMoved = (vMousePos.x != vPrevMousePos_.x) || (vMousePos.y != vPrevMousePos_.y);
				if (bIsMoved && iHovered >= 0)
					Select(iHovered);

				vPrevMousePos_ = vMousePos;

				/* 選べるボタンの上でクリックしたら、そのボタンで決める。*/
				if (g_mouse->IsTrigger(enMouseButtonLeft) && iHovered >= 0 && stButtons_[iHovered].bIsEnabled_)
				{
					Select(iHovered);
					bIsClicked = true;
				}
			}

			/* 決める。*/
			if (bIsClicked || stInput.IsTrigger(nsData::EnAction::Confirm))
			{
				enDecidedCommand_ = (iSelectedIndex_ == iLiveButtonIndex_)
					? EnResultCommand::WinningLive
					: EnResultCommand::Title;
			}

			for (int i = 0; i < iButtonNum_; i++)
				RefreshButton(stButtons_[i], i == iSelectedIndex_);
		}


		void ResultCommandBar::Draw(RenderContext& rc)
		{
			for (CommandButton& stButton : stButtons_)
			{
				/* 絵のボタンは縁も文字も絵に描かれているので、絵だけを描く。*/
				if (stButton.bIsImage_)
				{
					stButton.stBodySprite_.Draw(rc);
					continue;
				}

				stButton.stRimSprite_.Draw(rc);
				stButton.stBodySprite_.Draw(rc);
				stButton.stMainFont_.Draw(rc);
				stButton.stSubFont_.Draw(rc);
			}

			stGuideFont_.Draw(rc);
		}


		EnResultCommand ResultCommandBar::PopDecidedCommand()
		{
			const EnResultCommand enCommand = enDecidedCommand_;
			enDecidedCommand_ = EnResultCommand::None;
			return enCommand;
		}


		void ResultCommandBar::SetupButton(CommandButton& stButton, const Vector3& vCenter, const Vector4& vBodyColor, const wchar_t* pMainText, const wchar_t* pSubText, bool bIsEnabled)
		{
			stButton.vCenter_ = vCenter;
			stButton.vSize_ = Vector2(fButtonWidth_, fButtonHeight_);
			stButton.bIsEnabled_ = bIsEnabled;
			stButton.bIsImage_ = false;
			stButton.vBodyColor_ = bIsEnabled ? vBodyColor : vDisabledBodyColor_;

			/* 同じ丸い板を、白で一回り大きく敷いて縁にする。*/
			stButton.stRimSprite_.Init(sButtonSpritePath_, fButtonWidth_ + fRimThickness_ * 2.0f, fButtonHeight_ + fRimThickness_ * 2.0f);
			stButton.stRimSprite_.SetPosition(vCenter);

			stButton.stBodySprite_.Init(sButtonSpritePath_, fButtonWidth_, fButtonHeight_);
			stButton.stBodySprite_.SetPosition(vCenter);

			/* 文字は板の中心に横中央でそろえる。拡大しても文字は動かさない(読みやすさを優先)。*/
			const Vector4& vTextColor = bIsEnabled ? vTextColor_ : vDisabledTextColor_;
			stButton.stMainFont_.SetScale(fMainTextScale_);
			stButton.stMainFont_.SetColor(vTextColor);
			stButton.stMainFont_.SetisDrawShadow(true);
			stButton.stMainFont_.SetText(pMainText);
			PlaceCentered(stButton.stMainFont_, vCenter.x, vCenter.y + fMainTextOffsetY_);

			stButton.stSubFont_.SetScale(fSubTextScale_);
			stButton.stSubFont_.SetColor(vTextColor);
			stButton.stSubFont_.SetText(pSubText);
			PlaceCentered(stButton.stSubFont_, vCenter.x, vCenter.y + fSubTextOffsetY_);
		}


		void ResultCommandBar::SetupImageButton(CommandButton& stButton, const Vector3& vCenter, const char* pImagePath, float fWidth, float fHeight, bool bIsEnabled)
		{
			stButton.vCenter_ = vCenter;
			stButton.vSize_ = Vector2(fWidth, fHeight);
			stButton.bIsEnabled_ = bIsEnabled;
			stButton.bIsImage_ = true;

			/* 絵は色を差し替えられないので、選べないときは暗くして見せる。*/
			stButton.vBodyColor_ = bIsEnabled ? vImageColor_ : ScaleBrightness(vImageColor_, fDisabledBrightness_);

			stButton.stBodySprite_.Init(pImagePath, fWidth, fHeight);
			stButton.stBodySprite_.SetPosition(vCenter);
		}


		void ResultCommandBar::RefreshButton(CommandButton& stButton, bool bIsSelected)
		{
			/* 選ばれたボタンは一回り大きくして脈打たせ、選ばれていないボタンは暗くする。*/
			float fScale = 1.0f;
			float fBrightness = fIdleBrightness_;
			if (bIsSelected)
			{
				fScale = fSelectedScale_ + sinf(fPulseTime_ * fPulseSpeed_) * fPulseScale_;
				fBrightness = 1.0f;
			}

			const Vector3 vScale(fScale, fScale, 1.0f);
			stButton.stBodySprite_.SetScale(vScale);
			stButton.stBodySprite_.SetMulColor(ScaleBrightness(stButton.vBodyColor_, fBrightness));
			stButton.stBodySprite_.Update();

			/* 絵のボタンには縁が無い。*/
			if (stButton.bIsImage_)
				return;

			stButton.stRimSprite_.SetScale(vScale);
			stButton.stRimSprite_.SetMulColor(ScaleBrightness(vRimColor_, fBrightness));
			stButton.stRimSprite_.Update();
		}


		int ResultCommandBar::FindHoveredButton() const
		{
			if (g_mouse == nullptr)
				return -1;

			const Vector2 vMousePos = g_mouse->GetSpritePos();
			for (int i = 0; i < iButtonNum_; i++)
			{
				const Vector3& vCenter = stButtons_[i].vCenter_;
				const Vector2& vSize = stButtons_[i].vSize_;
				if (fabsf(vMousePos.x - vCenter.x) <= vSize.x * 0.5f
					&& fabsf(vMousePos.y - vCenter.y) <= vSize.y * 0.5f)
					return i;
			}

			return -1;
		}


		void ResultCommandBar::Select(int iIndex)
		{
			/* 選べないボタンへは移さない。*/
			if (iIndex < 0 || iIndex >= iButtonNum_ || !stButtons_[iIndex].bIsEnabled_)
				return;

			iSelectedIndex_ = iIndex;
		}
	}
}
