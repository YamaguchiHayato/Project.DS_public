#include "stdafx.h"
#include "LunaticConfirmEffect.h"
#include "Src/Sound/SoundManager.h"
#include "Src/Sound/Types.h"
#include <algorithm>
#include <cmath>

namespace
{
	/*--------------------------------------------------------------------------*/
	/* 共通数値・画面サイズ定数                                                 */
	/*--------------------------------------------------------------------------*/
	constexpr float ZERO_F = 0.0f;									//!< 初期値・ゼロ基準値。
	constexpr float HALF = 0.5f;									//!< 半分計算用の係数。
	constexpr float ONE_F = 1.0f;									//!< 等倍スケール・完了率上限値。
	constexpr float SCREEN_W = 1920.0f;								//!< 基準スクリーン横幅（px）。
	constexpr float SCREEN_H = 1080.0f;								//!< 基準スクリーン縦幅（px）。

	/*--------------------------------------------------------------------------*/
	/* シェーダー（.fx）パス                                                    */
	/*--------------------------------------------------------------------------*/
	const char* VORTEX_FX_PATH = "Assets/shader/Difficulty/LunaticVortex.fx";					//!< 渦巻きシェーダーパス。
	const char* SWIRL_WARP_FX_PATH = "Assets/shader/Difficulty/LunaticSwirlWarp.fx";			//!< 予備シェーダーパス。
	const char* HEARTBEAT_WAVE_FX_PATH = "Assets/shader/Difficulty/LunaticHeartbeatWave.fx";	//!< 鼓動波紋シェーダーパス。
	const char* CRACK_FX_PATH = "Assets/shader/Difficulty/LunaticCrack.fx";						//!< 亀裂ラインシェーダーパス。
	const char* TEAR_MASK_FX_PATH = "Assets/shader/Difficulty/LunaticTearMask.fx";				//!< 予備シェーダーパス。
	const char* EYE_FLARE_FX_PATH = "Assets/shader/Difficulty/LunaticEyeFlare.fx";				//!< 放射状眼光シェーダーパス。
	const char* EYE_OPEN_FX_PATH = "Assets/shader/Difficulty/LunaticEyeOpen.fx";				//!< 閉じた目をめくるシェーダーパス。

	/*--------------------------------------------------------------------------*/
	/* 2048x2048 高解像度アセット基準定数                                       */
	/*--------------------------------------------------------------------------*/
	constexpr float TEX_2048 = 2048.0f;								//!< 目・裂け目・両手の元解像度（2048x2048）。
	constexpr float CENTER_Y = 0.0f;								//!< 画面中央の Y 座標。
	constexpr float CENTER_UV_Y = 0.50f;							//!< シェーダー中心の UV_Y 座標。
	constexpr float SHARDS_BASE_SIZE = 960.0f;						//!< 予備破片基準サイズ（px）。

	/*--------------------------------------------------------------------------*/
	/* タイムライン区切り定数（渦巻き 1.8s 完了後の経過秒数）                   */
	/*--------------------------------------------------------------------------*/
	constexpr float BLACK_END_SEC = 0.55f;							//!< ② 黒画面（静寂の間）終了。
	constexpr float HEARTBEAT_END_SEC = 3.10f;						//!< ③ ドクン加速（1回→2回→3回→連打）終了。
	constexpr float CRACK_HOLD_END_SEC = 4.35f;						//!< ④ バリバリ（ヒビ＆両手掴み→力みタメ）終了。
	constexpr float TEAR_BURST_END_SEC = 4.70f;						//!< ④ バリバリ（一気に引き裂き全開）終了。
	constexpr float EYE_OPEN_END_SEC = 6.50f;						//!< ⑤ 閉じた目がゆっくり開ききる秒数。
	constexpr float EYE_STARE_END_SEC = 7.30f;						//!< ⑤ 開ききった目で睨みつける終了。
	constexpr float BLACKOUT_FADE_END_SEC = 7.80f;					//!< ⑥ 暗転～⑦ フェード終了。
	constexpr float SEQUENCE_END_SEC = 8.30f;						//!< ⑧ ローディング遷移タイミング。

	/*--------------------------------------------------------------------------*/
	/* 2048x2048 アセット用 スケール定数                                        */
	/*--------------------------------------------------------------------------*/
	constexpr float HAND_GRAB_SCALE = 0.52f;						//!< ヒビを掴んだときの両手スケール。
	constexpr float HAND_HOLD_X_SCALE = 0.60f;						//!< タメ終了時の両手 X スケール。
	constexpr float HAND_BURST_X_SCALE = 1.15f;						//!< 引き裂き全開時の両手 X スケール。
	constexpr float RIFT_HOLD_X_SCALE = 0.42f;						//!< タメ終了時の裂け目 X スケール。
	constexpr float RIFT_BURST_X_SCALE = 0.92f;						//!< 引き裂き全開時の裂け目 X スケール。
	constexpr float RIFT_BASE_Y_SCALE = 0.62f;						//!< 裂け目の Y スケール。
	constexpr float EYE_BASE_SCALE = 0.44f;							//!< 目の基準スケール（開ききったとき 1:1 等比）。

	const Vector4 COLOR_BLACK = { 0.0f, 0.0f, 0.0f, 1.0f };			//!< 完全な黒背景カラー。

	float EaseOutCubic(float t)
	{
		return ONE_F - ((ONE_F - t) * (ONE_F - t) * (ONE_F - t));
	}

	float EaseOutExpo(float t)
	{
		return (t >= ONE_F) ? ONE_F : (ONE_F - std::pow(2.0f, -10.0f * t));
	}

	float EaseInOutSine(float t)
	{
		return -(std::cos(3.14159265f * t) - ONE_F) * HALF;
	}
}


namespace nsApp
{
	namespace nsUI
	{
		void LunaticConfirmEffect::Initialize(UICanvas& canvas, const DifficultyVisualBank& bank)
		{
			/* 描画順（奥から手前）：黒背景 → 白目 → 瞳 → 裂け目 → 両手 → 暗転フェード */
			pBlackBg_ = canvas.CreateUI<ImageUI>();
			pBlackBg_->Initialize(bank.GetWhiteTexturePath(), SCREEN_W, SCREEN_H, Vector3::Zero, Vector3::One, Quaternion::Identity);
			pBlackBg_->SetMulColor(COLOR_BLACK);

			/* 4枚すべて 2048x2048 の元解像度を維持して初期化する。*/
			pEyeBase_ = canvas.CreateUI<ImageUI>();
			pEyeBase_->Initialize(bank.GetLunaticEyeBasePath(), TEX_2048, TEX_2048, { ZERO_F, CENTER_Y, ZERO_F }, Vector3::One, Quaternion::Identity);

			pEyePupil_ = canvas.CreateUI<ImageUI>();
			pEyePupil_->Initialize(bank.GetLunaticEyePupilPath(), TEX_2048, TEX_2048, { ZERO_F, CENTER_Y, ZERO_F }, Vector3::One, Quaternion::Identity);

			pScreenRift_ = canvas.CreateUI<ImageUI>();
			pScreenRift_->Initialize(bank.GetLunaticScreenRiftPath(), TEX_2048, TEX_2048, { ZERO_F, CENTER_Y, ZERO_F }, Vector3::One, Quaternion::Identity);

			pHandImage_ = canvas.CreateUI<ImageUI>();
			pHandImage_->Initialize(bank.GetLunaticHandPath(), TEX_2048, TEX_2048, { ZERO_F, CENTER_Y, ZERO_F }, Vector3::One, Quaternion::Identity);

			/* ⑥～⑦ 暗転フェード用オーバーレイ。*/
			pFlashOverlay_ = canvas.CreateUI<ImageUI>();
			pFlashOverlay_->Initialize(bank.GetWhiteTexturePath(), SCREEN_W, SCREEN_H, Vector3::Zero, Vector3::One, Quaternion::Identity);

			/* 予備パーツ（未使用）。*/
			pRedShards_ = canvas.CreateUI<ImageUI>();
			pRedShards_->Initialize(bank.GetHardSkullShardsPath(), SHARDS_BASE_SIZE, SHARDS_BASE_SIZE, { ZERO_F, CENTER_Y, ZERO_F }, Vector3::One, Quaternion::Identity);

			/* 各フェーズ用のシェーダースプライトを初期化する。*/
			vortexSprite_.InitEffect(bank.GetWhiteTexturePath(), SCREEN_W, SCREEN_H, VORTEX_FX_PATH, AlphaBlendMode_Trans);
			swirlWarpSprite_.InitEffect(bank.GetWhiteTexturePath(), SCREEN_W, SCREEN_H, SWIRL_WARP_FX_PATH, AlphaBlendMode_Trans);
			heartbeatWaveSprite_.InitEffect(bank.GetWhiteTexturePath(), SCREEN_W, SCREEN_H, HEARTBEAT_WAVE_FX_PATH, AlphaBlendMode_Add);
			crackSprite_.InitEffect(bank.GetWhiteTexturePath(), SCREEN_W, SCREEN_H, CRACK_FX_PATH, AlphaBlendMode_Trans);
			tearMaskSprite_.InitEffect(bank.GetWhiteTexturePath(), SCREEN_W, SCREEN_H, TEAR_MASK_FX_PATH, AlphaBlendMode_Trans);
			eyeFlareSprite_.InitEffect(bank.GetWhiteTexturePath(), SCREEN_W, SCREEN_H, EYE_FLARE_FX_PATH, AlphaBlendMode_Add);
			eyeClosedSprite_.InitEffect(bank.GetLunaticEyeClosedPath(), TEX_2048, TEX_2048, EYE_OPEN_FX_PATH, AlphaBlendMode_Trans);

			HideAllParts();
		}


		void LunaticConfirmEffect::StartSequence()
		{
			isPlaying_ = true;
			isFinished_ = false;
			beatPlayed_ = false;
			tearPlayed_ = false;
			heartbeatHandle_ = INVALID_SOUND_HANDLE;
			timer_ = ZERO_F;
			suctionScale_ = ONE_F;
			HideAllParts();
		}


		void LunaticConfirmEffect::HideAllParts()
		{
			if (pBlackBg_ != nullptr) pBlackBg_->SetIsDraw(false);
			if (pEyeBase_ != nullptr) pEyeBase_->SetIsDraw(false);
			if (pEyePupil_ != nullptr) pEyePupil_->SetIsDraw(false);
			if (pScreenRift_ != nullptr) pScreenRift_->SetIsDraw(false);
			if (pHandImage_ != nullptr) pHandImage_->SetIsDraw(false);
			if (pRedShards_ != nullptr) pRedShards_->SetIsDraw(false);
			if (pFlashOverlay_ != nullptr) pFlashOverlay_->SetIsDraw(false);

			vortexSprite_.SetActive(false);
			swirlWarpSprite_.SetActive(false);
			heartbeatWaveSprite_.SetActive(false);
			crackSprite_.SetActive(false);
			tearMaskSprite_.SetActive(false);
			eyeFlareSprite_.SetActive(false);
			eyeClosedSprite_.SetActive(false);
		}


		void LunaticConfirmEffect::Update(float deltaTime)
		{
			if (!isPlaying_ || isFinished_)
				return;

			timer_ += deltaTime;
			shakeX_ = ZERO_F;
			shakeY_ = ZERO_F;

			/* ②黒画面 → ③ドクン加速 → ④バリバリ → ⑤閉じた目がゆっくり開く → ⑥暗転 → ⑦フェード */
			if (timer_ < HEARTBEAT_END_SEC)
				UpdatePhase2Heartbeat();
			else if (timer_ < TEAR_BURST_END_SEC)
				UpdatePhase3ScreenTear();
			else
				UpdatePhase4ThirdEye();

			if (timer_ >= SEQUENCE_END_SEC)
				isFinished_ = true;
		}


		void LunaticConfirmEffect::Render(RenderContext& rc)
		{
			if (!isPlaying_ || isFinished_)
				return;

			if (vortexSprite_.IsActive())
				vortexSprite_.Draw(rc);

			if (swirlWarpSprite_.IsActive())
				swirlWarpSprite_.Draw(rc);

			if (heartbeatWaveSprite_.IsActive())
				heartbeatWaveSprite_.Draw(rc);

			if (crackSprite_.IsActive())
				crackSprite_.Draw(rc);

			if (tearMaskSprite_.IsActive())
				tearMaskSprite_.Draw(rc);

			if (eyeClosedSprite_.IsActive())
				eyeClosedSprite_.Draw(rc);

			if (eyeFlareSprite_.IsActive())
				eyeFlareSprite_.Draw(rc);
		}


		void LunaticConfirmEffect::UpdateVortexOverlay(float timeSec, float prog, float centerYUv)
		{
			isPlaying_ = true;
			isFinished_ = false;
			swirlWarpSprite_.SetActive(false);

			if (pBlackBg_ != nullptr)
			{
				pBlackBg_->SetIsDraw(true);
				pBlackBg_->SetMulColor(COLOR_BLACK);
			}

			/* TODO: ① 渦巻き吸い込み SE が入ったら初回フレームで再生する。*/
			const float fadeOut = ONE_F - (std::max)(ZERO_F, (prog - 0.72f) / 0.28f);
			vortexSprite_.SetActive(true);
			vortexSprite_.SetEffectParam(timeSec, LunaticEffectSprite::EnEffectMode::Vortex, prog, centerYUv);
			vortexSprite_.UpdateTransform(Vector3::Zero, Quaternion::Identity, Vector3::One, { ONE_F, ONE_F, ONE_F, fadeOut });
		}


		void LunaticConfirmEffect::UpdateSwirlSuction(float timeSec, float prog, float centerYUv)
		{
			(void)timeSec;
			(void)prog;
			(void)centerYUv;
		}


		void LunaticConfirmEffect::UpdatePhase2Heartbeat()
		{
			vortexSprite_.SetActive(false);
			swirlWarpSprite_.SetActive(false);
			crackSprite_.SetActive(false);
			tearMaskSprite_.SetActive(false);
			eyeFlareSprite_.SetActive(false);
			if (pFlashOverlay_ != nullptr) pFlashOverlay_->SetIsDraw(false);
			if (pRedShards_ != nullptr) pRedShards_->SetIsDraw(false);
			if (pEyeBase_ != nullptr) pEyeBase_->SetIsDraw(false);
			if (pEyePupil_ != nullptr) pEyePupil_->SetIsDraw(false);
			if (pScreenRift_ != nullptr) pScreenRift_->SetIsDraw(false);
			if (pHandImage_ != nullptr) pHandImage_->SetIsDraw(false);

			if (pBlackBg_ != nullptr)
			{
				pBlackBg_->SetIsDraw(true);
				pBlackBg_->SetMulColor(COLOR_BLACK);
			}

			/* ② 黒画面（静寂の間）。*/
			if (timer_ < BLACK_END_SEC)
			{
				heartbeatWaveSprite_.SetActive(false);
				return;
			}

			/* ③ ドクン加速（1回 → 2回 → 3回 → 連打）。*/
			if (!beatPlayed_)
			{
				beatPlayed_ = true;
				heartbeatHandle_ = SoundManager::Get().PlaySE(enSoundKind_Lunatic_Heartbeat);
			}

			const float span = (std::max)(0.01f, HEARTBEAT_END_SEC - BLACK_END_SEC);
			const float prog = (std::min)(ONE_F, (timer_ - BLACK_END_SEC) / span);

			/* 後半ほど間隔が詰まって加速する拍（phase の進みが二次関数的に速くなる）。*/
			const float beatCount = prog * 1.6f + prog * prog * 6.5f;
			const float beatT = beatCount - std::floor(beatCount);

			const float beatShake = (8.0f + prog * 14.0f) * std::exp(-beatT * 7.5f);
			shakeX_ = std::sin(timer_ * 140.0f) * beatShake;
			shakeY_ = std::cos(timer_ * 170.0f) * beatShake;

			heartbeatWaveSprite_.SetActive(true);
			heartbeatWaveSprite_.SetEffectParam(timer_, LunaticEffectSprite::EnEffectMode::Vortex, beatT, CENTER_UV_Y);
			heartbeatWaveSprite_.UpdateTransform({ shakeX_, shakeY_, ZERO_F }, Quaternion::Identity, Vector3::One, Vector4::White);
		}


		void LunaticConfirmEffect::UpdatePhase3ScreenTear()
		{
			/* ④ バリバリバリバリ（ヒビ＆両手掴み → 力みタメ → 一気に引き裂く）。*/
			vortexSprite_.SetActive(false);
			swirlWarpSprite_.SetActive(false);
			heartbeatWaveSprite_.SetActive(false);
			tearMaskSprite_.SetActive(false);
			eyeFlareSprite_.SetActive(false);
			if (pFlashOverlay_ != nullptr) pFlashOverlay_->SetIsDraw(false);
			if (pRedShards_ != nullptr) pRedShards_->SetIsDraw(false);
			if (pEyeBase_ != nullptr) pEyeBase_->SetIsDraw(false);
			if (pEyePupil_ != nullptr) pEyePupil_->SetIsDraw(false);

			if (pBlackBg_ != nullptr)
			{
				pBlackBg_->SetIsDraw(true);
				pBlackBg_->SetMulColor(COLOR_BLACK);
			}

			float handScaleX = HAND_GRAB_SCALE;
			float handScaleY = HAND_GRAB_SCALE;
			float riftScaleX = 0.24f;
			float shakeAmp = ZERO_F;
			float tiltDeg = ZERO_F;

			if (timer_ < CRACK_HOLD_END_SEC)
			{
				const float holdSpan = (std::max)(0.01f, CRACK_HOLD_END_SEC - HEARTBEAT_END_SEC);
				const float holdT = (std::min)(ONE_F, (timer_ - HEARTBEAT_END_SEC) / holdSpan);

				/* 鼓動SEをフェードアウトさせながらヒビを加速させる。*/
				if (auto* se = SoundManager::Get().FindSE(heartbeatHandle_))
					se->SetVolume((std::max)(ZERO_F, ONE_F - holdT * 1.4f));

				crackSprite_.SetActive(true);
				crackSprite_.SetEffectParam(timer_, LunaticEffectSprite::EnEffectMode::RedCrack, holdT, CENTER_UV_Y);
				crackSprite_.UpdateTransform({ shakeX_, shakeY_, ZERO_F }, Quaternion::Identity, Vector3::One, Vector4::White);

				handScaleX = HAND_GRAB_SCALE + (HAND_HOLD_X_SCALE - HAND_GRAB_SCALE) * holdT;
				handScaleY = HAND_GRAB_SCALE;
				riftScaleX = 0.24f + (RIFT_HOLD_X_SCALE - 0.24f) * holdT;
				shakeAmp = 10.0f + holdT * 20.0f;
				tiltDeg = std::sin(timer_ * 55.0f) * (1.5f + holdT * 2.0f);
			}
			else
			{
				/* 一気に引き裂く瞬間：鼓動SEを止めて Break SE を鳴らす。*/
				crackSprite_.SetActive(false);
				if (!tearPlayed_)
				{
					tearPlayed_ = true;
					SoundManager::Get().StopSE(heartbeatHandle_);
					heartbeatHandle_ = INVALID_SOUND_HANDLE;
					SoundManager::Get().PlaySE(enSoundKind_Lunatic_Break);
				}

				const float burstSpan = (std::max)(0.01f, TEAR_BURST_END_SEC - CRACK_HOLD_END_SEC);
				const float burstT = (std::min)(ONE_F, (timer_ - CRACK_HOLD_END_SEC) / burstSpan);
				const float expo = EaseOutExpo(burstT);

				handScaleX = HAND_HOLD_X_SCALE + (HAND_BURST_X_SCALE - HAND_HOLD_X_SCALE) * expo;
				handScaleY = HAND_GRAB_SCALE + 0.14f * expo;
				riftScaleX = RIFT_HOLD_X_SCALE + (RIFT_BURST_X_SCALE - RIFT_HOLD_X_SCALE) * expo;
				shakeAmp = 32.0f * (ONE_F - burstT * 0.5f);
				tiltDeg = std::sin(timer_ * 75.0f) * 3.0f * (ONE_F - burstT);
			}

			shakeX_ = std::sin(timer_ * 220.0f) * shakeAmp;
			shakeY_ = std::cos(timer_ * 260.0f) * shakeAmp;

			if (pScreenRift_ != nullptr)
			{
				pScreenRift_->SetIsDraw(true);
				pScreenRift_->SetPosition({ shakeX_ * 0.5f, CENTER_Y + shakeY_ * 0.5f, ZERO_F });
				pScreenRift_->SetSize(riftScaleX, RIFT_BASE_Y_SCALE);
				pScreenRift_->SetMulColor(Vector4::White);
			}

			if (pHandImage_ != nullptr)
			{
				Quaternion handRot = Quaternion::Identity;
				handRot.SetRotationDegZ(tiltDeg);
				pHandImage_->SetIsDraw(true);
				pHandImage_->SetPosition({ shakeX_ * 0.85f, CENTER_Y + shakeY_ * 0.85f, ZERO_F });
				pHandImage_->SetRotation(handRot);
				pHandImage_->SetSize(handScaleX, handScaleY);
				pHandImage_->SetMulColor(Vector4::White);
			}
		}


		void LunaticConfirmEffect::UpdatePhase4ThirdEye()
		{
			vortexSprite_.SetActive(false);
			swirlWarpSprite_.SetActive(false);
			heartbeatWaveSprite_.SetActive(false);
			crackSprite_.SetActive(false);
			tearMaskSprite_.SetActive(false);
			if (pRedShards_ != nullptr) pRedShards_->SetIsDraw(false);

			if (pBlackBg_ != nullptr)
			{
				pBlackBg_->SetIsDraw(true);
				pBlackBg_->SetMulColor(COLOR_BLACK);
			}

			/* ⑥ 暗転 ～ ⑦ フェード ～ ⑧ ローディング前 */
			if (timer_ >= EYE_STARE_END_SEC)
			{
				eyeClosedSprite_.SetActive(false);
				eyeFlareSprite_.SetActive(false);
				if (pScreenRift_ != nullptr)
					pScreenRift_->SetIsDraw(false);
				if (pHandImage_ != nullptr)
					pHandImage_->SetIsDraw(false);

				const float fadeSpan = (std::max)(0.01f, BLACKOUT_FADE_END_SEC - EYE_STARE_END_SEC);
				const float fadeT = (std::min)(ONE_F, (timer_ - EYE_STARE_END_SEC) / fadeSpan);

				if (pFlashOverlay_ != nullptr)
				{
					pFlashOverlay_->SetIsDraw(true);
					pFlashOverlay_->SetMulColor({ 0.0f, 0.0f, 0.0f, fadeT });
				}
				if (fadeT >= ONE_F)
				{
					if (pEyeBase_ != nullptr) 
						pEyeBase_->SetIsDraw(false);

					if (pEyePupil_ != nullptr)
						pEyePupil_->SetIsDraw(false);
				}
				return;
			}

			if (pFlashOverlay_ != nullptr) 
				pFlashOverlay_->SetIsDraw(false);

			const float openSpan = (std::max)(0.01f, EYE_OPEN_END_SEC - TEAR_BURST_END_SEC);
			const float openT = (std::min)(ONE_F, (timer_ - TEAR_BURST_END_SEC) / openSpan);
			const float openEase = EaseInOutSine(openT);

			const bool isStarePhase = (timer_ >= EYE_OPEN_END_SEC);
			const float stareT = isStarePhase
				? (std::min)(ONE_F, (timer_ - EYE_OPEN_END_SEC) / (std::max)(0.01f, EYE_STARE_END_SEC - EYE_OPEN_END_SEC))
				: ZERO_F;

			/* 両手と裂け目はスッと外側へ引く。*/
			const float handFade = (std::max)(ZERO_F, ONE_F - openT * 2.8f);
			if (pScreenRift_ != nullptr)
			{
				pScreenRift_->SetIsDraw(handFade > 0.01f);
				pScreenRift_->SetPosition({ ZERO_F, CENTER_Y, ZERO_F });
				pScreenRift_->SetSize(RIFT_BURST_X_SCALE + openT * 0.25f, RIFT_BASE_Y_SCALE);
				pScreenRift_->SetMulColor({ ONE_F, ONE_F, ONE_F, handFade });
			}
			if (pHandImage_ != nullptr)
			{
				pHandImage_->SetIsDraw(handFade > 0.01f);
				pHandImage_->SetPosition({ ZERO_F, CENTER_Y, ZERO_F });
				pHandImage_->SetRotation(Quaternion::Identity);
				pHandImage_->SetSize(HAND_BURST_X_SCALE + openT * 0.30f, HAND_GRAB_SCALE + 0.14f);
				pHandImage_->SetMulColor({ ONE_F, ONE_F, ONE_F, handFade });
			}

			/* 目が合った瞬間の「ドンッ！」振動。*/
			const float lockOnShake = isStarePhase ? (22.0f * (ONE_F - EaseOutCubic(stareT))) : (2.0f * openT);
			shakeX_ = std::sin(timer_ * 230.0f) * lockOnShake;
			shakeY_ = std::cos(timer_ * 270.0f) * lockOnShake;

			const float baseScale = EYE_BASE_SCALE * (1.0f + 0.05f * openT + 0.04f * EaseOutCubic(stareT));
			const float eyeAlpha = (std::min)(ONE_F, openT * 3.0f);
			const Vector3 eyePos = { shakeX_ * 0.35f, CENTER_Y + shakeY_ * 0.35f, ZERO_F };

			/* 白目と瞳が画像上で少し上寄りなので、閉じた目・眼光フレアの中心に合わせて下へ微調整する。*/
			constexpr float EYE_OFFSET_Y = -35.0f;	// ※ まだ上なら -45.0f、下がりすぎたら -20.0f に調整

			const Vector3 closedPos = { shakeX_ * 0.35f, CENTER_Y + shakeY_ * 0.35f, ZERO_F };
			const Vector3 openEyePos = { closedPos.x, closedPos.y + EYE_OFFSET_Y, ZERO_F };

			/* 1. 奥：白目ベース（1:1等比・潰さない）。*/
			if (pEyeBase_ != nullptr)
			{
				pEyeBase_->SetIsDraw(true);
				pEyeBase_->SetPosition(openEyePos);
				pEyeBase_->SetSize(baseScale, baseScale);
				pEyeBase_->SetMulColor({ ONE_F, ONE_F, ONE_F, eyeAlpha });
			}

			/* 2. 中：瞳（まずはズレ確認のため視線オフセットを控えめにする）。*/
			const float gazeT = (std::min)(ONE_F, (std::max)(ZERO_F, (openT - 0.55f) / 0.35f));
			const float gazeEase = ONE_F - EaseOutCubic(gazeT);
			const float gazeOffsetX = -25.0f * gazeEase;

			const float pupilShrink = isStarePhase ? (1.06f - 0.24f * EaseOutExpo(stareT * 2.5f)) : 1.0f;
			if (pEyePupil_ != nullptr)
			{
				pEyePupil_->SetIsDraw(true);
				pEyePupil_->SetPosition({ openEyePos.x + gazeOffsetX, openEyePos.y, ZERO_F });
				pEyePupil_->SetSize(baseScale * pupilShrink, baseScale * pupilShrink);
				pEyePupil_->SetMulColor({ ONE_F, ONE_F, ONE_F, eyeAlpha });
			}

			/* 3. 手前：閉じた目（シェーダーで真ん中から上下にめくって開く）。*/
			if (openT < 0.99f)
			{
				eyeClosedSprite_.SetActive(true);
				eyeClosedSprite_.SetEffectParam(timer_, LunaticEffectSprite::EnEffectMode::Vortex, openEase, CENTER_UV_Y);
				eyeClosedSprite_.UpdateTransform(closedPos, Quaternion::Identity, { baseScale, baseScale, ONE_F }, { ONE_F, ONE_F, ONE_F, eyeAlpha });
			}
			else
				eyeClosedSprite_.SetActive(false);
		}
	}
}