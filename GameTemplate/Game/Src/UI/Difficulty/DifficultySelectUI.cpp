#include "stdafx.h"
#include "DifficultySelectUI.h"
#include "Src/Input/MenuRawInput.h"
#include "Src/Sound/SoundManager.h"
#include "Src/Sound/Types.h"
#include <algorithm>
#include <cmath>


namespace
{
	/*--------------------------------------------------------------------------*/
	/* 共通数値・角度変換定数                                                   */
	/*--------------------------------------------------------------------------*/
	constexpr float HALF = 0.5f;											//!< 中央揃え・半分計算用の係数。
	constexpr float ZERO_F = 0.0f;											//!< 初期値・ゼロ基準値。
	constexpr float ONE_F = 1.0f;											//!< 等倍スケール・完了率上限値。
	constexpr float PI = 3.14159265f;										//!< 円周率。
	constexpr float TWO_PI = PI * 2.0f;										//!< 360度（ラジアン）。
	constexpr float DEG_HALF_CIRCLE = 180.0f;								//!< 半周角度（度）。
	constexpr float RAD_TO_DEG = DEG_HALF_CIRCLE / PI;						//!< ラジアンから度数法への変換係数。
	constexpr wchar_t ASCII_MAX_CODE = 0x007F;								//!< 半角 ASCII 文字コードの上限。

	/*--------------------------------------------------------------------------*/
	/* 画面・デルタタイム定数                                                   */
	/*--------------------------------------------------------------------------*/
	constexpr float SCREEN_W = 1920.0f;										//!< 基準スクリーン横幅（px）。
	constexpr float SCREEN_H = 1080.0f;										//!< 基準スクリーン縦幅（px）。
	constexpr float SCREEN_HALF_W = SCREEN_W * HALF;							//!< 基準スクリーン半幅（960px）。
	constexpr float SCREEN_HALF_H = SCREEN_H * HALF;							//!< 基準スクリーン半高（540px）。
	constexpr float MAX_DELTA_TIME = 0.05f;									//!< フレーム落ちで演出が飛ぶのを防ぐデルタタイム上限（秒）。
	constexpr float OFFSCREEN_Y = -4000.0f;									//!< テキスト非表示化用の画面外 Y 座標（px）。

	/*--------------------------------------------------------------------------*/
	/* シリンダー拡大レイアウト定数                                             */
	/*--------------------------------------------------------------------------*/
	constexpr float CYLINDER_TEX_W = 866.0f;								//!< cylinder.DDS の元画像横幅（px）。
	constexpr float CYLINDER_TEX_H = 955.0f;								//!< cylinder.DDS の元画像縦幅（px）。
	constexpr float CYLINDER_ZOOM = 1.95f;									//!< シリンダーの表示拡大率。
	constexpr float CYLINDER_DRAW_W = CYLINDER_TEX_W * CYLINDER_ZOOM;		//!< シリンダーの描画横幅（px）。
	constexpr float CYLINDER_DRAW_H = CYLINDER_TEX_H * CYLINDER_ZOOM;		//!< シリンダーの描画縦幅（px）。
	const Vector2 CYLINDER_CENTER = { 0.0f, -520.0f };						//!< シリンダー回転中心座標。
	constexpr float CHAMBER_BASE_RADIUS = 335.0f;							//!< 元画像上での中心から各穴までの距離（px）。
	constexpr float CHAMBER_RADIUS = CHAMBER_BASE_RADIUS * CYLINDER_ZOOM;	//!< 拡大後の中心から各穴までの距離（px）。
	constexpr float LUNA_CYLINDER_TEX_W = 2048.0f;							//!< cylinder_lunastic.dds の元画像横幅（px）。
	constexpr float LUNA_CYLINDER_TEX_H = 2048.0f;							//!< cylinder_lunastic.dds の元画像縦幅（px）。
	constexpr float LUNA_CYLINDER_FIT_SCALE = CYLINDER_DRAW_H / LUNA_CYLINDER_TEX_H;	//!< 通常シリンダーと同じ画面高さに揃える倍率。
	constexpr float LUNA_CYLINDER_DRAW_W = LUNA_CYLINDER_TEX_W * LUNA_CYLINDER_FIT_SCALE;	//!< 描画横幅（px）。
	constexpr float LUNA_CYLINDER_DRAW_H = LUNA_CYLINDER_TEX_H * LUNA_CYLINDER_FIT_SCALE;	//!< 描画縦幅（px）。

	/*--------------------------------------------------------------------------*/
	/* Lunatic 渦巻き演出定数                                                   */
	/*--------------------------------------------------------------------------*/
	constexpr float LUNA_SUCTION_SEC = 1.80f;								//!< 渦巻き演出の再生時間（秒）。

	/*--------------------------------------------------------------------------*/
	/* 12時以外の穴を減光するシェード窓定数                                     */
	/*--------------------------------------------------------------------------*/
	constexpr float SHADE_WINDOW_HALF_W = 290.0f;
	constexpr float SHADE_WINDOW_BOTTOM_Y = -155.0f;
	constexpr float SIDE_SHADE_W = SCREEN_HALF_W - SHADE_WINDOW_HALF_W;
	constexpr float SIDE_SHADE_H = SCREEN_HALF_H - SHADE_WINDOW_BOTTOM_Y;
	constexpr float SIDE_SHADE_CENTER_X = (SCREEN_HALF_W + SHADE_WINDOW_HALF_W) * HALF;
	constexpr float SIDE_SHADE_CENTER_Y = (SCREEN_HALF_H + SHADE_WINDOW_BOTTOM_Y) * HALF;
	constexpr float BOTTOM_SHADE_H = SHADE_WINDOW_BOTTOM_Y - (-SCREEN_HALF_H);
	constexpr float BOTTOM_SHADE_CENTER_Y = (SHADE_WINDOW_BOTTOM_Y + (-SCREEN_HALF_H)) * HALF;

	/*--------------------------------------------------------------------------*/
	/* 下部テキスト・矢印のレイアウト定数                                       */
	/*--------------------------------------------------------------------------*/
	const wchar_t* SUB_LABEL_TEXT = L"DIFFICULTY";
	const wchar_t* LEFT_ARROW_TEXT = L"<";
	const wchar_t* RIGHT_ARROW_TEXT = L">";
	const Vector2 TEXT_PIVOT = { 0.5f, 0.5f };
	constexpr float SUB_LABEL_SCALE = 0.65f;
	constexpr float SUB_LABEL_Y = -225.0f;
	constexpr float TITLE_SCALE = 1.35f;
	constexpr float TITLE_Y = -280.0f;
	constexpr float DESC_SCALE = 0.75f;
	constexpr float DESC_Y = -365.0f;
	constexpr float ARROW_SCALE = 1.15f;
	constexpr float ARROW_HALF_SPAN = 280.0f;
	constexpr float HALF_CHAR_WIDTH = 22.3f;
	constexpr float FULL_CHAR_WIDTH = 37.5f;

	/*--------------------------------------------------------------------------*/
	/* 回転・補間定数（6穴：60度刻み）                                          */
	/*--------------------------------------------------------------------------*/
	constexpr int CHAMBER_DIVISIONS = 6;
	constexpr float STEP_RAD = TWO_PI / static_cast<float>(CHAMBER_DIVISIONS);
	constexpr float WRAP_STEP_MULTIPLIER = 1.5f;
	constexpr float ROTATE_DURATION_SINGLE = 0.24f;
	constexpr float ROTATE_DURATION_WRAP = 0.36f;
	constexpr float FADE_IN_SPEED = 3.0f;
	constexpr float DECIDE_SEQ_DURATION = 0.35f;

	const Vector4 BG_COLOR = { 0.04f, 0.04f, 0.06f, 1.0f };
	const Vector4 DIM_SHADE_COLOR = { 0.04f, 0.04f, 0.06f, 0.84f };
	const Vector4 FADE_COLOR = { 0.0f, 0.0f, 0.0f, 1.0f };
	const Vector4 TEXT_COLOR = Vector4::White;

	/*--------------------------------------------------------------------------*/
	/* Lunatic フェーズ0：テキストグリッチ演出定数                              */
	/*--------------------------------------------------------------------------*/
	constexpr float GLITCH_CYCLE_SEC = 1.85f;
	constexpr float GLITCH_DURATION_SEC = 0.045f;
	constexpr float GLITCH_OFFSET_X = 14.0f;


	float WrapAnglePi(float rad)
	{
		while (rad > PI)
			rad -= TWO_PI;
		while (rad < -PI)
			rad += TWO_PI;
		return rad;
	}

	float CalcDirectedAngleDiff(float currentRad, float targetRad, int dir)
	{
		return (static_cast<float>(dir) * WrapAnglePi(targetRad - currentRad) >= ZERO_F)
			? (WrapAnglePi(targetRad - currentRad) - static_cast<float>(dir) * TWO_PI)
			: WrapAnglePi(targetRad - currentRad);
	}

	float EaseOutCubic(float t)
	{
		return ONE_F - ((ONE_F - t) * (ONE_F - t) * (ONE_F - t));
	}

	Vector4 LerpColor(const Vector4& a, const Vector4& b, float t)
	{
		return {
			a.x + (b.x - a.x) * t,
			a.y + (b.y - a.y) * t,
			a.z + (b.z - a.z) * t,
			a.w + (b.w - a.w) * t
		};
	}

	float EstimateTextWidth(const wchar_t* text, float scale)
	{
		if (text == nullptr)
			return ZERO_F;

		float width = ZERO_F;
		for (const wchar_t* p = text; *p != L'\0'; ++p)
			width += ((*p <= ASCII_MAX_CODE) ? HALF_CHAR_WIDTH : FULL_CHAR_WIDTH) * scale;

		return width;
	}
}


namespace nsApp
{
	namespace nsUI
	{
		bool DifficultySelectUI::Start()
		{
			pCanvas_ = std::make_unique<UICanvas>();
			pVisualBank_ = std::make_unique<DifficultyVisualBank>();
			pChamberAnimator_ = std::make_unique<ChamberAnimator>();
			pLunaticConfirm_ = std::make_unique<LunaticConfirmEffect>();

			pCurrentData_ = pVisualBank_->GetByIndex(selectedIndex_);

			CreateBackground();
			CreateCylinder();
			CreateDimShades();
			CreateChamberAnimation();
			CreateInfoTexts();
			CreateFadeOverlay();

			pLunaticConfirm_->Initialize(*pCanvas_, *pVisualBank_);

			InitializeState();
			return true;
		}


		void DifficultySelectUI::Render(RenderContext& rc)
		{
			if (pCanvas_ != nullptr)
				pCanvas_->Render(rc);

			if (isLunaticConfirmSeq_ && pLunaticConfirm_ != nullptr)
				pLunaticConfirm_->Render(rc);
		}


		void DifficultySelectUI::CreateBackground()
		{
			pBgImage_ = pCanvas_->CreateUI<ImageUI>();
			pBgImage_->Initialize(pVisualBank_->GetWhiteTexturePath(), SCREEN_W, SCREEN_H, Vector3::Zero, Vector3::One, Quaternion::Identity);
			pBgImage_->SetMulColor(BG_COLOR);
			pBgImage_->SetIsDraw(true);
		}


		void DifficultySelectUI::CreateCylinder()
		{
			pCylinderImage_ = pCanvas_->CreateUI<ImageUI>();
			pCylinderImage_->Initialize(pVisualBank_->GetCylinderTexturePath(), CYLINDER_DRAW_W, CYLINDER_DRAW_H, { CYLINDER_CENTER.x, CYLINDER_CENTER.y, ZERO_F }, Vector3::One, Quaternion::Identity);
			pCylinderImage_->SetMulColor(pCurrentData_->themeColor);
			pCylinderImage_->SetIsDraw(true);

			pLunaticCylinderImage_ = pCanvas_->CreateUI<ImageUI>();
			pLunaticCylinderImage_->Initialize
			(
				pVisualBank_->GetLunaticCylinderPath(),
				LUNA_CYLINDER_DRAW_W,
				LUNA_CYLINDER_DRAW_H,
				{ CYLINDER_CENTER.x, CYLINDER_CENTER.y, ZERO_F },
				Vector3::One,
				Quaternion::Identity
			);
			pLunaticCylinderImage_->SetMulColor(Vector4::White);
			pLunaticCylinderImage_->SetIsDraw(false);
		}


		void DifficultySelectUI::CreateDimShades()
		{
			struct ShadeRect
			{
				float x;
				float y;
				float w;
				float h;
			};

			static constexpr ShadeRect RECTS[SHADE_COUNT] =
			{
				{ -SIDE_SHADE_CENTER_X, SIDE_SHADE_CENTER_Y,   SIDE_SHADE_W, SIDE_SHADE_H },
				{ SIDE_SHADE_CENTER_X, SIDE_SHADE_CENTER_Y,   SIDE_SHADE_W, SIDE_SHADE_H },
				{ ZERO_F,              BOTTOM_SHADE_CENTER_Y, SCREEN_W,     BOTTOM_SHADE_H },
			};
			for (int i = 0; i < SHADE_COUNT; ++i)
			{
				dimShades_[i] = pCanvas_->CreateUI<ImageUI>();
				dimShades_[i]->Initialize(pVisualBank_->GetWhiteTexturePath(), RECTS[i].w, RECTS[i].h, { RECTS[i].x, RECTS[i].y, ZERO_F }, Vector3::One, Quaternion::Identity);
				dimShades_[i]->SetMulColor(DIM_SHADE_COLOR);
				dimShades_[i]->SetIsDraw(true);
			}
		}


		void DifficultySelectUI::CreateChamberAnimation()
		{
			pChamberAnimator_->Initialize(*pCanvas_, *pVisualBank_);
		}


		void DifficultySelectUI::CreateInfoTexts()
		{
			pSubLabelText_ = pCanvas_->CreateUI<StringUI>();
			pSubLabelText_->Initialize
			(
				SUB_LABEL_TEXT,
				SUB_LABEL_SCALE,
				{ -EstimateTextWidth(SUB_LABEL_TEXT, SUB_LABEL_SCALE) * HALF, SUB_LABEL_Y, ZERO_F },
				TEXT_COLOR,
				TEXT_PIVOT,
				ZERO_F
			);

			pTitleText_ = pCanvas_->CreateUI<StringUI>();
			pTitleText_->Initialize
			(
				pCurrentData_->name,
				TITLE_SCALE,
				{ -EstimateTextWidth(pCurrentData_->name, TITLE_SCALE) * HALF, TITLE_Y, ZERO_F },
				TEXT_COLOR,
				TEXT_PIVOT,
				ZERO_F
			);

			pLeftArrowText_ = pCanvas_->CreateUI<StringUI>();
			pLeftArrowText_->Initialize(
				LEFT_ARROW_TEXT,
				ARROW_SCALE,
				{ -ARROW_HALF_SPAN - EstimateTextWidth(LEFT_ARROW_TEXT, ARROW_SCALE) * HALF, TITLE_Y, ZERO_F },
				TEXT_COLOR,
				TEXT_PIVOT,
				ZERO_F
			);

			pRightArrowText_ = pCanvas_->CreateUI<StringUI>();
			pRightArrowText_->Initialize(
				RIGHT_ARROW_TEXT,
				ARROW_SCALE,
				{ ARROW_HALF_SPAN - EstimateTextWidth(RIGHT_ARROW_TEXT, ARROW_SCALE) * HALF, TITLE_Y, ZERO_F },
				TEXT_COLOR,
				TEXT_PIVOT,
				ZERO_F
			);

			pDescText_ = pCanvas_->CreateUI<StringUI>();
			pDescText_->Initialize(
				pCurrentData_->description,
				DESC_SCALE,
				{ -EstimateTextWidth(pCurrentData_->description, DESC_SCALE) * HALF, DESC_Y, ZERO_F },
				TEXT_COLOR,
				TEXT_PIVOT,
				ZERO_F
			);
		}


		void DifficultySelectUI::CreateFadeOverlay()
		{
			pFadeImage_ = pCanvas_->CreateUI<ImageUI>();
			pFadeImage_->Initialize(pVisualBank_->GetWhiteTexturePath(), SCREEN_W, SCREEN_H, Vector3::Zero, Vector3::One, Quaternion::Identity);
			pFadeImage_->SetMulColor(FADE_COLOR);
			pFadeImage_->SetIsDraw(true);
		}


		void DifficultySelectUI::InitializeState()
		{
			currentAngle_ = WrapAnglePi(-static_cast<float>(pCurrentData_->chamberIndex) * STEP_RAD);
			startAngle_ = currentAngle_;
			targetAngle_ = currentAngle_;

			currentCylinderColor_ = pCurrentData_->themeColor;
			startCylinderColor_ = currentCylinderColor_;
			targetCylinderColor_ = currentCylinderColor_;

			pChamberAnimator_->TriggerArrivalBurst();
			RefreshInfoText();
			UpdateCarousel();
			pCanvas_->Update();
		}


		void DifficultySelectUI::Update()
		{
			deltaTime_ = (std::min)(MAX_DELTA_TIME, g_gameTime->GetFrameDeltaTime());

			if (isLoadingSeq_)
			{
				UpdateLoadSequence();
				pCanvas_->Update();
				return;
			}

			if (fadeAlpha_ > ZERO_F)
			{
				fadeAlpha_ = (std::max)(ZERO_F, fadeAlpha_ - deltaTime_ * FADE_IN_SPEED);
				pFadeImage_->SetMulColor({ FADE_COLOR.x, FADE_COLOR.y, FADE_COLOR.z, fadeAlpha_ });
			}

			UpdateInput();
			UpdateCarousel();
			pCanvas_->Update();
		}


		void DifficultySelectUI::UpdateInput()
		{
			nsMenuRawInput::ReadPadStickMenu(stickUp_, stickDown_, stickLeft_, stickRight_);

			trgLeft_ = nsMenuRawInput::IsKeyTrigger
			(
				nsMenuRawInput::IsKeyDown('A') || nsMenuRawInput::IsKeyDown(VK_LEFT) || stickLeft_ || nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonLeft),
				wasLeft_
			);

			trgRight_ = nsMenuRawInput::IsKeyTrigger
			(
				nsMenuRawInput::IsKeyDown('D') || nsMenuRawInput::IsKeyDown(VK_RIGHT) || stickRight_ || nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonRight),
				wasRight_
			);

			trgEnter_ = nsMenuRawInput::IsKeyTrigger
			(
				nsMenuRawInput::IsKeyDown(VK_RETURN) || nsMenuRawInput::IsKeyDown(VK_SPACE) || nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonA),
				wasEnter_
			);

			trgCancel_ = nsMenuRawInput::IsKeyTrigger
			(
				nsMenuRawInput::IsKeyDown(VK_ESCAPE) || nsMenuRawInput::IsKeyDown(VK_BACK) || nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonB),
				wasCancel_
			);

			if (trgLeft_)
				StepSelection(-1);
			else if (trgRight_)
				StepSelection(+1);

			if (trgEnter_)
			{
				isLoadingSeq_ = true;
				loadSeqTimer_ = ZERO_F;
				suctionRotRad_ = ZERO_F;

				const bool isLunatic = (pCurrentData_ != nullptr) && (pCurrentData_->difficulty == nsData::EnDifficulty::enLunastic);

				if (isLunatic && pLunaticConfirm_ != nullptr)
				{
					isLunaticConfirmSeq_ = true;
					SetInfoTextsHiddenForConfirm(false, ZERO_F);
					pLunaticConfirm_->StartSequence();
				}
				else
				{
					isLunaticConfirmSeq_ = false;
					SoundManager::Get().PlaySE(enSoundKind_Recolver_Reload);
				}
				return;
			}

			if (trgCancel_)
			{
				SoundManager::Get().PlaySE(enSoundKind_BackMenu);
				isCancelled_ = true;
			}
		}


		void DifficultySelectUI::StepSelection(int dir)
		{
			selectedIndex_ = (selectedIndex_ + dir + DIFFICULTY_COUNT) % DIFFICULTY_COUNT;
			pCurrentData_ = pVisualBank_->GetByIndex(selectedIndex_);

			angleDiff_ = CalcDirectedAngleDiff(currentAngle_, -static_cast<float>(pCurrentData_->chamberIndex) * STEP_RAD, dir);
			currentRotateDuration_ = (std::fabs(angleDiff_) > STEP_RAD * WRAP_STEP_MULTIPLIER) ? ROTATE_DURATION_WRAP : ROTATE_DURATION_SINGLE;
			startAngle_ = currentAngle_;
			targetAngle_ = startAngle_ + angleDiff_;

			startCylinderColor_ = currentCylinderColor_;
			targetCylinderColor_ = pCurrentData_->themeColor;

			rotateTimer_ = ZERO_F;
			isRotating_ = true;

			SoundManager::Get().PlaySE(enSoundKind_MoveCursor);
			RefreshInfoText();
		}


		void DifficultySelectUI::UpdateCarousel()
		{
			if (isRotating_)
			{
				rotateTimer_ += deltaTime_;
				rotateEase_ = EaseOutCubic((std::min)(ONE_F, rotateTimer_ / currentRotateDuration_));

				currentAngle_ = startAngle_ + (targetAngle_ - startAngle_) * rotateEase_;
				currentCylinderColor_ = LerpColor(startCylinderColor_, targetCylinderColor_, rotateEase_);

				if (rotateTimer_ >= currentRotateDuration_)
				{
					currentAngle_ = WrapAnglePi(targetAngle_);
					currentCylinderColor_ = targetCylinderColor_;
					isRotating_ = false;
					pChamberAnimator_->TriggerArrivalBurst();
				}
			}

			const bool isLunaticSelected = (pCurrentData_->difficulty == nsData::EnDifficulty::enLunastic);
			cylinderRot_.SetRotationDegZ(-currentAngle_ * RAD_TO_DEG);
			if (pCylinderImage_ != nullptr)
			{
				pCylinderImage_->SetIsDraw(!isLunaticSelected);
				pCylinderImage_->SetRotation(cylinderRot_);
				pCylinderImage_->SetMulColor(currentCylinderColor_);
			}

			if (pLunaticCylinderImage_ != nullptr)
			{
				pLunaticCylinderImage_->SetIsDraw(isLunaticSelected);
				pLunaticCylinderImage_->SetRotation(cylinderRot_);
				pLunaticCylinderImage_->SetMulColor(Vector4::White);
			}

			activeSlotAngle_ = currentAngle_ + static_cast<float>(pCurrentData_->chamberIndex) * STEP_RAD;
			chamberFocus_ = ONE_F - (std::min)(ONE_F, std::fabs(WrapAnglePi(activeSlotAngle_)) / STEP_RAD);
			chamberCenter_ =
			{
				CYLINDER_CENTER.x + std::sin(activeSlotAngle_) * CHAMBER_RADIUS,
				CYLINDER_CENTER.y + std::cos(activeSlotAngle_) * CHAMBER_RADIUS
			};

			pChamberAnimator_->Update(deltaTime_, chamberCenter_, chamberFocus_, isRotating_, pCurrentData_);
			UpdateLunaticTextGlitch();
		}


		void DifficultySelectUI::UpdateLoadSequence()
		{
			if (isLunaticConfirmSeq_ && pLunaticConfirm_ != nullptr)
			{
				loadSeqTimer_ += deltaTime_;

				/* 完全な黒背景（RGB: 0, 0, 0）にして通常 UI を隠す。*/
				if (pBgImage_ != nullptr)
				{
					pBgImage_->SetIsDraw(true);
					pBgImage_->SetMulColor({ 0.0f, 0.0f, 0.0f, 1.0f });
				}
				for (int i = 0; i < SHADE_COUNT; ++i)
				{
					if (dimShades_[i] != nullptr)
						dimShades_[i]->SetIsDraw(false);
				}
				if (pCylinderImage_ != nullptr)
					pCylinderImage_->SetIsDraw(false);
				if (pLunaticCylinderImage_ != nullptr)
					pLunaticCylinderImage_->SetIsDraw(false);

				SetInfoTextsHiddenForConfirm(false, ZERO_F);

				/* 0.0s ～ 0.7s：EaseIn を強めにかけた渦巻き吸い込み。*/
				if (loadSeqTimer_ < LUNA_SUCTION_SEC)
				{
					const float rawT = (std::min)(ONE_F, loadSeqTimer_ / LUNA_SUCTION_SEC);
					const float easeInT = rawT * rawT * rawT;
					pLunaticConfirm_->UpdateVortexOverlay(loadSeqTimer_, easeInT);
					return;
				}

				/* 0.7s 以降：鼓動 → ヒビ＆手 → こじ開け → 開眼 → 急ズーム暗転。*/
				pLunaticConfirm_->Update(deltaTime_);

				if (pLunaticConfirm_->IsFinished())
					isDecided_ = true;

				return;
			}

			loadSeqTimer_ += deltaTime_;
			pFadeImage_->SetMulColor
			(
				{
					FADE_COLOR.x,
					FADE_COLOR.y,
					FADE_COLOR.z,
					(std::min)(ONE_F, loadSeqTimer_ / DECIDE_SEQ_DURATION)
				}
			);

			if (loadSeqTimer_ >= DECIDE_SEQ_DURATION)
				isDecided_ = true;
		}


		void DifficultySelectUI::SetInfoTextsHiddenForConfirm(bool visible, float scale)
		{
			(void)scale;
			const float targetY = visible ? 0.0f : OFFSCREEN_Y;

			if (pSubLabelText_ != nullptr)
				pSubLabelText_->transform_.localPosition_ = { -EstimateTextWidth(SUB_LABEL_TEXT, SUB_LABEL_SCALE) * HALF, visible ? SUB_LABEL_Y : targetY, ZERO_F };
			if (pTitleText_ != nullptr && pCurrentData_ != nullptr)
				pTitleText_->transform_.localPosition_ = { -EstimateTextWidth(pCurrentData_->name, TITLE_SCALE) * HALF, visible ? TITLE_Y : targetY, ZERO_F };
			if (pDescText_ != nullptr && pCurrentData_ != nullptr)
				pDescText_->transform_.localPosition_ = { -EstimateTextWidth(pCurrentData_->description, DESC_SCALE) * HALF, visible ? DESC_Y : targetY, ZERO_F };
			if (pLeftArrowText_ != nullptr)
				pLeftArrowText_->transform_.localPosition_ = { -ARROW_HALF_SPAN - EstimateTextWidth(LEFT_ARROW_TEXT, ARROW_SCALE) * HALF, visible ? TITLE_Y : targetY, ZERO_F };
			if (pRightArrowText_ != nullptr)
				pRightArrowText_->transform_.localPosition_ = { ARROW_HALF_SPAN - EstimateTextWidth(RIGHT_ARROW_TEXT, ARROW_SCALE) * HALF, visible ? TITLE_Y : targetY, ZERO_F };
		}


		void DifficultySelectUI::RefreshInfoText()
		{
			if (pCurrentData_ == nullptr)
				return;

			if (pTitleText_ != nullptr)
			{
				pTitleText_->UpdateText(pCurrentData_->name);
				titleBaseX_ = -EstimateTextWidth(pCurrentData_->name, TITLE_SCALE) * HALF;
				pTitleText_->transform_.localPosition_.x = titleBaseX_;
			}

			if (pDescText_ != nullptr)
			{
				pDescText_->UpdateText(pCurrentData_->description);
				descBaseX_ = -EstimateTextWidth(pCurrentData_->description, DESC_SCALE) * HALF;
				pDescText_->transform_.localPosition_.x = descBaseX_;
			}
		}


		void DifficultySelectUI::UpdateLunaticTextGlitch()
		{
			const bool isLunaticIdle = (pCurrentData_ != nullptr)
				&& (pCurrentData_->difficulty == nsData::EnDifficulty::enLunastic)
				&& !isRotating_;

			if (!isLunaticIdle)
			{
				glitchTimer_ = ZERO_F;
				if (pTitleText_ != nullptr)
					pTitleText_->transform_.localPosition_.x = titleBaseX_;
				if (pDescText_ != nullptr)
					pDescText_->transform_.localPosition_.x = descBaseX_;
				return;
			}

			glitchTimer_ += deltaTime_;
			const float cyclePos = std::fmod(glitchTimer_, GLITCH_CYCLE_SEC);
			const bool isGlitchFrame = (cyclePos < GLITCH_DURATION_SEC);
			const float dir = (std::sin(glitchTimer_ * 120.0f) >= ZERO_F) ? ONE_F : -ONE_F;
			const float offsetX = isGlitchFrame ? (GLITCH_OFFSET_X * dir) : ZERO_F;

			if (pTitleText_ != nullptr)
				pTitleText_->transform_.localPosition_.x = titleBaseX_ + offsetX;
			if (pDescText_ != nullptr)
				pDescText_->transform_.localPosition_.x = descBaseX_ - offsetX * HALF;
		}
	}
}