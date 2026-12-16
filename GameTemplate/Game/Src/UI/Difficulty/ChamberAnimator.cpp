#include "stdafx.h"
#include "ChamberAnimator.h"
#include <algorithm>
#include <cmath>

namespace
{
	/*--------------------------------------------------------------------------*/
	/* 共通数値・角度変換定数                                                   */
	/*--------------------------------------------------------------------------*/
	constexpr float ZERO_F = 0.0f;							//!< ゼロ基準値。
	constexpr float HALF = 0.5f;							//!< 半分計算係数。
	constexpr float ONE_F = 1.0f;							//!< 等倍・完了率上限値。
	constexpr float TWO_PI = 6.2831853f;					//!< 360度（ラジアン）。
	constexpr float PI = 3.14159265f;						//!< 円周率。
	constexpr float DEG_HALF_CIRCLE = 180.0f;				//!< 半周角度（度）。
	constexpr float DEG_QUARTER_CIRCLE = 90.0f;				//!< 直角角度（度）。
	constexpr float DEG_DIAMOND_OFFSET = 45.0f;				//!< 正方形をひし形に傾ける角度（度）。
	constexpr float RAD_TO_DEG = DEG_HALF_CIRCLE / PI;		//!< ラジアンから度への変換係数。
	constexpr float FOCUS_VISIBLE_THRESHOLD = 0.05f;		//!< パーツを表示する最小フォーカスしきい値。

	/*--------------------------------------------------------------------------*/
	/* パーツ基準サイズ定数（px）                                               */
	/*--------------------------------------------------------------------------*/
	constexpr float SHOCKWAVE_BASE_SIZE = 210.0f;			//!< 衝撃波リングの基準直径。
	constexpr float OUTER_FRAME_BASE_SIZE = 140.0f;			//!< 外側回転フレームの基準サイズ。
	constexpr float INNER_FRAME_BASE_SIZE = 96.0f;			//!< 内側逆回転フレームの基準サイズ。
	constexpr float CROSS_LINE_LENGTH = 72.0f;				//!< 十字照準ラインの長さ。
	constexpr float CROSS_LINE_THICKNESS = 4.0f;			//!< 十字照準ラインの太さ。
	constexpr float ORBIT_DOT_SIZE = 14.0f;					//!< 軌道光点の基準サイズ。
	constexpr float MAIN_CORE_BASE_SIZE = 210.0f;			//!< 中央メインコアの基準サイズ。
	constexpr float SUB_CORE_BASE_SIZE = 235.0f;			//!< 回転サブコアの基準サイズ。
	constexpr float SOUL_BASE_SIZE = 125.0f;				//!< 抜け出る人魂（soul.DDS）の基準サイズ。

	/*--------------------------------------------------------------------------*/
	/* 到着衝撃波定数                                                           */
	/*--------------------------------------------------------------------------*/
	constexpr float BURST_DURATION = 0.45f;					//!< 衝撃波演出の継続時間（秒）。
	constexpr float BURST_EXPAND_SCALE = 1.35f;				//!< 衝撃波の最大拡大加算率。
	constexpr float BURST_BASE_ALPHA = 0.65f;				//!< 衝撃波の初期不透明度。

	/*--------------------------------------------------------------------------*/
	/* Tutorial（緑）：精密照準ロックオン定数                                   */
	/*--------------------------------------------------------------------------*/
	constexpr float TUT_CROSS_BASE_DIST = 66.0f;			//!< 照準ラインの基本中心距離（px）。
	constexpr float TUT_CROSS_PULSE_DIST = 10.0f;			//!< 照準ラインの収束幅（px）。
	constexpr float TUT_CROSS_SPEED = 2.4f;					//!< 照準収束の周期速度。

	/*--------------------------------------------------------------------------*/
	/* Easy（青）：周回軌道定数                                                 */
	/*--------------------------------------------------------------------------*/
	constexpr float EASY_ORBIT_RADIUS = 88.0f;				//!< 軌道光点の周回半径（px）。
	constexpr float EASY_ORBIT_SPEED = 1.9f;				//!< 軌道光点の周回角速度（ラジアン/秒）。

	/*--------------------------------------------------------------------------*/
	/* Hard（橙）：パーツ分け 60fps アニメーション定数                          */
	/*--------------------------------------------------------------------------*/
	constexpr float HARD_PART_SIZE = 240.0f;				//!< 各パーツの基準表示サイズ（px）。
	constexpr float HARD_CRACK_START_SEC = 0.12f;			//!< ヒビが光り始める秒数。
	constexpr float HARD_BURST_SEC = 0.50f;					//!< 頭頂が破裂する秒数。
	constexpr float HARD_PRE_SHAKE_AMP = 4.0f;				//!< 破裂直前の小刻み振動幅（px）。
	constexpr float HARD_PRE_SHAKE_FREQ = 95.0f;			//!< 破裂直前の振動周波数。
	constexpr float HARD_BURST_FLASH_DUR = 0.24f;			//!< 閃光フラッシュの継続時間（秒）。
	constexpr float HARD_TOP_FLY_DUR = 0.55f;				//!< 頭頂パーツが吹き飛んで消える時間（秒）。
	constexpr float HARD_TOP_FLY_X = 35.0f;					//!< 頭頂パーツの横飛び距離（px）。
	constexpr float HARD_TOP_FLY_Y = 125.0f;				//!< 頭頂パーツの上飛び距離（px）。
	constexpr float HARD_TOP_ROT_DEG = -42.0f;				//!< 頭頂パーツの最大回転角（度）。
	constexpr float HARD_SHARDS_DUR = 0.60f;				//!< 破片が飛び散って消える時間（秒）。
	constexpr float HARD_SHARDS_EXPAND = 0.65f;				//!< 破片の拡散スケール加算量。
	constexpr float HARD_SOUL_EMERGE_DUR = 0.45f;			//!< 魂が頭頂から伸びきる時間（秒）。
	constexpr float HARD_SOUL_FLOAT_SPEED = 4.5f;			//!< 魂の浮遊・揺らぎ速度。
	constexpr float HARD_SOUL_FLOAT_AMP = 8.0f;				//!< 魂の上下浮遊幅（px）。
	constexpr float HARD_SOUL_SWAY_AMP = 5.0f;				//!< 魂の左右揺れ幅（px）。
	constexpr float HARD_PARTICLE_CYCLE = 1.40f;			//!< 火の粉粒子が昇る1サイクル（秒）。
	constexpr float HARD_PARTICLE_RISE_Y = 85.0f;			//!< 火の粉粒子の上昇距離（px）。

	// 魂の位置を少し上げて顔との重なりを減らす（好みで 80.0f～100.0f で微調整）
	constexpr float HARD_SOUL_OFFSET_Y = 85.0f;				//!< 魂の基準Yオフセット（px）。

	// 火の粉定数（復活）
	constexpr float HARD_SPARK_BASE_SIZE = 16.0f;			//!< 火の粉ひし形の基準サイズ（px）。
	constexpr float HARD_SPARK_CYCLE_SEC = 1.60f;			//!< 火の粉1サイクルの秒数。
	constexpr float HARD_SPARK_START_RADIUS = 75.0f;		//!< 火の粉が出始める半径（px）。
	constexpr float HARD_SPARK_FLY_DIST = 280.0f;			//!< 火の粉がリング外へ飛ぶ距離（px）。
	constexpr float HARD_SPARK_RISE_Y = 130.0f;				//!< 火の粉が上方向へ舞い上がる加算距離（px）。
	constexpr float HARD_SPARK_MIN_SCALE = 0.45f;			//!< 火の粉の最小スケール倍率。
	constexpr float HARD_SPARK_SCALE_VAR = 0.75f;			//!< 火の粉の個体差スケール幅。
	constexpr int HARD_SPARK_SCALE_MOD = 3;					//!< 火の粉スケールバリエーションの周期数。

	/*--------------------------------------------------------------------------*/
	/* Lunatic（赤）：魂抜け＋振動＋明滅定数                                    */
	/*--------------------------------------------------------------------------*/
	constexpr float LUNA_SHAKE_AMP_X = 7.5f;				//!< 本体コアの横振動振幅（px）。
	constexpr float LUNA_SHAKE_AMP_Y = 6.5f;				//!< 本体コアの縦振動振幅（px）。
	constexpr float LUNA_SOUL_CYCLE_SEC = 1.05f;			//!< 魂が上へ抜けて消える1サイクルの秒数。
	constexpr float LUNA_SOUL_RISE_DIST = 115.0f;			//!< 魂残像が上方向へ昇る距離（px）。
	constexpr float LUNA_SOUL_SWAY_AMP = 14.0f;				//!< 魂残像が昇りながら左右に揺れる幅（px）。
	constexpr float LUNA_SOUL_SWAY_FREQ = 9.0f;				//!< 魂残像の左右揺れ周波数。
	constexpr float LUNA_SOUL_EXPAND_SCALE = 0.55f;			//!< 魂残像が消え際に膨張する加算スケール。
	constexpr float LUNA_SOUL_MAX_ALPHA = 0.72f;			//!< 魂残像の最大不透明度。
	constexpr float LUNA_SUB_CORE_ROT_SPEED = 180.0f;		//!< サブコアの回転速度（度/秒）。
	constexpr float LUNA_FLICKER_FREQ = 38.0f;				//!< 明滅フラッシュの周波数。
	constexpr float LUNA_FLICKER_BASE = 0.65f;				//!< 明滅時の最小輝度係数。
	constexpr float LUNA_FLICKER_RANGE = 0.35f;				//!< 明滅時の輝度変動幅。
	constexpr float LUNA_SPIKE_BASE_DIST = 74.0f;			//!< 放射スパイクラインの基準距離（px）。
	constexpr float LUNA_SPIKE_JITTER = 16.0f;				//!< 放射スパイクラインの伸縮幅（px）。
	const Vector4 CORE_HIGHLIGHT_COLOR = { 1.0f, 0.92f, 0.92f, 1.0f };	//!< 高輝度コア用の白寄りハイライトカラー。

	constexpr float LUNA_PART_SIZE = 240.0f;				//!< Lunatic パーツの基準表示サイズ（px）。
	constexpr float LUNA_MICRO_SHAKE_AMP_X = 2.5f;			//!< 骸骨の小刻み微振動X振幅（px）。
	constexpr float LUNA_MICRO_SHAKE_AMP_Y = 2.0f;			//!< 骸骨の小刻み微振動Y振幅（px）。
	constexpr float LUNA_SHAKE_FREQ_A = 67.0f;				//!< 擬似ランダム微振動の周波数A。
	constexpr float LUNA_SHAKE_FREQ_B = 91.0f;				//!< 擬似ランダム微振動の周波数B。
	constexpr float LUNA_SHAKE_FREQ_C = 79.0f;				//!< 擬似ランダム微振動の周波数C。
	constexpr float LUNA_SHAKE_FREQ_D = 113.0f;				//!< 擬似ランダム微振動の周波数D。
	constexpr float LUNA_HEARTBEAT_CYCLE = 1.15f;			//!< 茨の締め付け心拍周期（秒）。
	constexpr float LUNA_THORNS_SCALE_MIN = 0.96f;			//!< 茨の最小スケール（締め付け時）。
	constexpr float LUNA_THORNS_SCALE_MAX = 1.04f;			//!< 茨の最大スケール（膨張時）。

	/**
	 * @brief  オーバーシュートなしの EaseOutCubic 補間値を算出する。
	 * @param  t 0.0～1.0 の進行率。
	 * @return イージング後の 0.0～1.0。
	 */
	float EaseOutCubic(float t)
	{
		return ONE_F - ((ONE_F - t) * (ONE_F - t) * (ONE_F - t));
	}
}


namespace nsApp
{
	namespace nsUI
	{
		void ChamberAnimator::Initialize(UICanvas& canvas, const DifficultyVisualBank& bank)
		{
			/* 既存の CreateUI 手順に沿ってパーツ種別ごとに構築する。*/
			CreateShockwave(canvas, bank.GetSkullTexturePath());
			CreateFrames(canvas, bank.GetWhiteTexturePath());
			CreateLines(canvas, bank.GetWhiteTexturePath());
			CreateOrbitDots(canvas, bank.GetWhiteTexturePath());
			CreateCores(canvas, bank);
			CreateHardParts(canvas, bank);
			CreateLunaticParts(canvas, bank);
		}


		void ChamberAnimator::CreateShockwave(UICanvas& canvas, const char* cylinderPath)
		{
			/* 到着時衝撃波リングの UI を構築する。*/
			pShockwave_ = canvas.CreateUI<ImageUI>();
			pShockwave_->Initialize(cylinderPath, SHOCKWAVE_BASE_SIZE, SHOCKWAVE_BASE_SIZE, Vector3::Zero, Vector3::One, Quaternion::Identity);
			pShockwave_->SetIsDraw(false);
		}


		void ChamberAnimator::CreateFrames(UICanvas& canvas, const char* whitePath)
		{
			/* 外側・内側の回転フレーム UI を構築する。*/
			pOuterFrame_ = canvas.CreateUI<ImageUI>();
			pOuterFrame_->Initialize(whitePath, OUTER_FRAME_BASE_SIZE, OUTER_FRAME_BASE_SIZE, Vector3::Zero, Vector3::One, Quaternion::Identity);
			pOuterFrame_->SetIsDraw(false);

			/* 内側の逆回転フレーム UI を構築する。*/
			pInnerFrame_ = canvas.CreateUI<ImageUI>();
			pInnerFrame_->Initialize(whitePath, INNER_FRAME_BASE_SIZE, INNER_FRAME_BASE_SIZE, Vector3::Zero, Vector3::One, Quaternion::Identity);
			pInnerFrame_->SetIsDraw(false);
		}


		void ChamberAnimator::CreateLines(UICanvas& canvas, const char* whitePath)
		{
			/* 十字照準・スパイク用の放射ライン UI を構築する。*/
			for (int i = 0; i < CROSS_LINE_COUNT; ++i)
			{
				/* 十字照準ラインの UI を構築する。*/
				crossLines_[i] = canvas.CreateUI<ImageUI>();
				crossLines_[i]->Initialize(whitePath, CROSS_LINE_LENGTH, CROSS_LINE_THICKNESS, Vector3::Zero, Vector3::One, Quaternion::Identity);
				crossLines_[i]->SetIsDraw(false);
			}
		}


		void ChamberAnimator::CreateOrbitDots(UICanvas& canvas, const char* whitePath)
		{
			/* 周囲を周回する軌道光点 UI を構築する。*/
			for (int i = 0; i < ORBIT_DOT_COUNT; ++i)
			{
				/* 軌道光点の UI を構築する。*/
				orbitDots_[i] = canvas.CreateUI<ImageUI>();
				orbitDots_[i]->Initialize(whitePath, ORBIT_DOT_SIZE, ORBIT_DOT_SIZE, Vector3::Zero, Vector3::One, Quaternion::Identity);
				orbitDots_[i]->SetIsDraw(false);
			}
		}


		void ChamberAnimator::CreateCores(UICanvas& canvas, const DifficultyVisualBank& bank)
		{
			/* 通常ドクロ UI を構築する。*/
			pMainCore_ = canvas.CreateUI<ImageUI>();
			pMainCore_->Initialize(bank.GetSkullTexturePath(), MAIN_CORE_BASE_SIZE, MAIN_CORE_BASE_SIZE, Vector3::Zero, Vector3::One, Quaternion::Identity);
			pMainCore_->SetIsDraw(false);

			/* Lunatic 用のヒビ割れドクロ UI を構築する。*/
			pMadCore_ = canvas.CreateUI<ImageUI>();
			pMadCore_->Initialize(bank.GetMadSkullTexturePath(), MAIN_CORE_BASE_SIZE, MAIN_CORE_BASE_SIZE, Vector3::Zero, Vector3::One, Quaternion::Identity);
			pMadCore_->SetIsDraw(false);

			/* 背後残像ドクロ UI を構築する。*/
			pSubCore_ = canvas.CreateUI<ImageUI>();
			pSubCore_->Initialize(bank.GetMadSkullTexturePath(), SUB_CORE_BASE_SIZE, SUB_CORE_BASE_SIZE, Vector3::Zero, Vector3::One, Quaternion::Identity);
			pSubCore_->SetIsDraw(false);

			/* 抜け出る人魂（soul.DDS）UI を構築する。*/
			pSoulGhost_ = canvas.CreateUI<ImageUI>();
			pSoulGhost_->Initialize(bank.GetSoulTexturePath(), SOUL_BASE_SIZE, SOUL_BASE_SIZE, Vector3::Zero, Vector3::One, Quaternion::Identity);
			pSoulGhost_->SetIsDraw(false);
		}


		void ChamberAnimator::CreateHardParts(UICanvas& canvas, const DifficultyVisualBank& bank)
		{
			/* 奥から手前の描画順で Hard 用の9パーツを構築する。*/
			auto createPart = [&](const char* path) -> ImageUI*
				{
					ImageUI* pUI = canvas.CreateUI<ImageUI>();
					pUI->Initialize(path, HARD_PART_SIZE, HARD_PART_SIZE, Vector3::Zero, Vector3::One, Quaternion::Identity);
					pUI->SetIsDraw(false);
					return pUI;
				};

			/* Hard 用の9パーツのパスを取得する。*/
			pHardSoulTrail_ = createPart(bank.GetHardSoulTrailPath());
			pHardSoulMain_ = createPart(bank.GetHardSoulMainPath());
			pHardSkullBase_ = createPart(bank.GetHardSkullBasePath());
			pHardSkullBottom_ = createPart(bank.GetHardSkullBottomPath());
			pHardSkullTop_ = createPart(bank.GetHardSkullTopPath());
			pHardCrackGlow_ = createPart(bank.GetHardCrackGlowPath());
			pHardBurstFlash_ = createPart(bank.GetHardBurstFlashPath());
			pHardSkullShards_ = createPart(bank.GetHardSkullShardsPath());
			pHardSoulParticles_ = createPart(bank.GetHardSoulParticlesPath());

			/* Hard 用の火の粉（sparks）を構築する。*/
			for (int i = 0; i < HARD_SPARK_COUNT; ++i)
			{
				hardSparks_[i] = canvas.CreateUI<ImageUI>();
				hardSparks_[i]->Initialize(bank.GetWhiteTexturePath(), HARD_SPARK_BASE_SIZE, HARD_SPARK_BASE_SIZE, Vector3::Zero, Vector3::One, Quaternion::Identity);
				hardSparks_[i]->SetIsDraw(false);
			}
		}


		void ChamberAnimator::CreateLunaticParts(UICanvas& canvas, const DifficultyVisualBank& bank)
		{
			/* 奥（骸骨本体：他難易度と同じドクロ）→ 手前（有刺鉄線）の順で構築する。*/
			pLunaticSkullBase_ = canvas.CreateUI<ImageUI>();
			pLunaticSkullBase_->Initialize(bank.GetSkullTexturePath(), MAIN_CORE_BASE_SIZE, MAIN_CORE_BASE_SIZE, Vector3::Zero, Vector3::One, Quaternion::Identity);
			pLunaticSkullBase_->SetIsDraw(false);

			pLunaticSkullThorns_ = canvas.CreateUI<ImageUI>();
			pLunaticSkullThorns_->Initialize(bank.GetLunaticSkullThornsPath(), LUNA_PART_SIZE, LUNA_PART_SIZE, Vector3::Zero, Vector3::One, Quaternion::Identity);
			pLunaticSkullThorns_->SetIsDraw(false);
		}


		void ChamberAnimator::TriggerArrivalBurst()
		{
			/* 到着衝撃波と Hard 段階演出のタイマーをリセットする。*/
			arrivalBurstTimer_ = ZERO_F;
			hardSeqTimer_ = ZERO_F;
		}


		void ChamberAnimator::Update(float deltaTime, const Vector2& centerPos, float focus, bool isRotating, const std::shared_ptr<const DifficultyVisualData>& pData)
		{
			/* アニメーションタイマーを進める。*/
			animTimer_ += deltaTime;
			hardSeqTimer_ += deltaTime;
			HideAllParts();

			/* フォーカスが小さすぎる場合はパーツを非表示にして終了する。*/
			if (pData == nullptr || focus <= FOCUS_VISIBLE_THRESHOLD)
				return;

			/* 到着衝撃波を更新する。*/
			UpdateShockwave(deltaTime, centerPos, focus, isRotating, pData->themeColor);

			/* 関数テーブル経由で難易度に対応するアニメーションを実行する。*/
			(this->*animUpdateFuncs_[(std::max)(0, (std::min)(DIFFICULTY_COUNT - 1, static_cast<int>(pData->difficulty)))])(centerPos, focus, *pData);
		}


		void ChamberAnimator::HideAllParts()
		{
			/* 全パーツを非表示にする。*/
			if (pShockwave_ != nullptr) pShockwave_->SetIsDraw(false);
			if (pOuterFrame_ != nullptr) pOuterFrame_->SetIsDraw(false);
			if (pInnerFrame_ != nullptr) pInnerFrame_->SetIsDraw(false);
			if (pMainCore_ != nullptr) pMainCore_->SetIsDraw(false);
			if (pMadCore_ != nullptr) pMadCore_->SetIsDraw(false);
			if (pSubCore_ != nullptr) pSubCore_->SetIsDraw(false);
			if (pSoulGhost_ != nullptr) pSoulGhost_->SetIsDraw(false);

			/* 十字照準ライン・軌道光点を非表示にする。*/
			for (int i = 0; i < CROSS_LINE_COUNT; ++i)
				if (crossLines_[i] != nullptr) crossLines_[i]->SetIsDraw(false);
			for (int i = 0; i < ORBIT_DOT_COUNT; ++i)
				if (orbitDots_[i] != nullptr) orbitDots_[i]->SetIsDraw(false);

			/* Hard 用の9パーツを非表示にする。*/
			if (pHardSoulTrail_ != nullptr) pHardSoulTrail_->SetIsDraw(false);
			if (pHardSoulMain_ != nullptr) pHardSoulMain_->SetIsDraw(false);
			if (pHardSkullBase_ != nullptr) pHardSkullBase_->SetIsDraw(false);
			if (pHardSkullBottom_ != nullptr) pHardSkullBottom_->SetIsDraw(false);
			if (pHardSkullTop_ != nullptr) pHardSkullTop_->SetIsDraw(false);
			if (pHardCrackGlow_ != nullptr) pHardCrackGlow_->SetIsDraw(false);
			if (pHardBurstFlash_ != nullptr) pHardBurstFlash_->SetIsDraw(false);
			if (pHardSkullShards_ != nullptr) pHardSkullShards_->SetIsDraw(false);
			if (pHardSoulParticles_ != nullptr) pHardSoulParticles_->SetIsDraw(false);

			/* Hard 用の火の粉（sparks）を非表示にする。*/
			for (int i = 0; i < HARD_SPARK_COUNT; ++i)
				if (hardSparks_[i] != nullptr) hardSparks_[i]->SetIsDraw(false);

			if (pLunaticSkullBase_ != nullptr) pLunaticSkullBase_->SetIsDraw(false);
			if (pLunaticSkullThorns_ != nullptr) pLunaticSkullThorns_->SetIsDraw(false);
		}


		void ChamberAnimator::UpdateShockwave(float deltaTime, const Vector2& centerPos, float focus, bool isRotating, const Vector4& themeColor)
		{
			/* 到着衝撃波のアニメーションを更新する。*/
			if (isRotating || arrivalBurstTimer_ >= BURST_DURATION)
				return;

			/* 到着衝撃波のタイマーを進める。*/
			arrivalBurstTimer_ += deltaTime;
			pShockwave_->SetIsDraw(true);
			pShockwave_->SetPosition({ centerPos.x, centerPos.y, ZERO_F });
			pShockwave_->SetSize(
				ONE_F + EaseOutCubic((std::min)(ONE_F, arrivalBurstTimer_ / BURST_DURATION)) * BURST_EXPAND_SCALE,
				ONE_F + EaseOutCubic((std::min)(ONE_F, arrivalBurstTimer_ / BURST_DURATION)) * BURST_EXPAND_SCALE
			);
			pShockwave_->SetMulColor({ themeColor.x, themeColor.y, themeColor.z, (ONE_F - (std::min)(ONE_F, arrivalBurstTimer_ / BURST_DURATION)) * BURST_BASE_ALPHA * focus });
		}


		void ChamberAnimator::UpdateTutorialAnim(const Vector2& centerPos, float focus, const DifficultyVisualData& data)
		{
			/* 十字照準ラインの収束。*/
			for (int i = 0; i < CROSS_LINE_COUNT; ++i)
			{
				workRot_.SetRotationDegZ(static_cast<float>(i) * DEG_QUARTER_CIRCLE);
				crossLines_[i]->SetIsDraw(true);
				crossLines_[i]->SetPosition
				(
					{
						centerPos.x + std::cos((static_cast<float>(i) * DEG_QUARTER_CIRCLE) / RAD_TO_DEG) * (TUT_CROSS_BASE_DIST + std::sin(animTimer_ * TUT_CROSS_SPEED) * TUT_CROSS_PULSE_DIST),
						centerPos.y + std::sin((static_cast<float>(i) * DEG_QUARTER_CIRCLE) / RAD_TO_DEG) * (TUT_CROSS_BASE_DIST + std::sin(animTimer_ * TUT_CROSS_SPEED) * TUT_CROSS_PULSE_DIST),
						ZERO_F
					}
				);
				crossLines_[i]->SetRotation(workRot_);
				crossLines_[i]->SetSize(ONE_F, ONE_F);
				crossLines_[i]->SetMulColor({ data.themeColor.x, data.themeColor.y, data.themeColor.z, focus });
			}

			/* 中央の骸骨の呼吸脈動（傾きなし）。*/
			pMainCore_->SetIsDraw(true);
			pMainCore_->SetPosition({ centerPos.x, centerPos.y, ZERO_F });
			pMainCore_->SetRotation(Quaternion::Identity);
			pMainCore_->SetSize
			(
				ONE_F + std::sin(animTimer_ * data.animSpec.corePulseSpeed) * data.animSpec.corePulseAmp,
				ONE_F + std::sin(animTimer_ * data.animSpec.corePulseSpeed) * data.animSpec.corePulseAmp
			);
			pMainCore_->SetMulColor({ data.themeColor.x, data.themeColor.y, data.themeColor.z, focus });
		}


		void ChamberAnimator::UpdateEasyAnim(const Vector2& centerPos, float focus, const DifficultyVisualData& data)
		{
			/* 周囲を周回する 2 つの光点。*/
			workRot_.SetRotationDegZ(DEG_DIAMOND_OFFSET);
			for (int i = 0; i < ORBIT_DOT_COUNT; ++i)
			{
				orbitDots_[i]->SetIsDraw(true);
				orbitDots_[i]->SetPosition
				(
					{
						centerPos.x + std::cos(animTimer_ * EASY_ORBIT_SPEED + static_cast<float>(i) * PI) * EASY_ORBIT_RADIUS,
						centerPos.y + std::sin(animTimer_ * EASY_ORBIT_SPEED + static_cast<float>(i) * PI) * EASY_ORBIT_RADIUS,
						ZERO_F
					}
				);
				orbitDots_[i]->SetRotation(workRot_);
				orbitDots_[i]->SetSize(ONE_F, ONE_F);
				orbitDots_[i]->SetMulColor({ data.themeColor.x, data.themeColor.y, data.themeColor.z, focus });
			}

			/* 上下にフワフワ浮遊する骸骨。*/
			pMainCore_->SetIsDraw(true);
			pMainCore_->SetPosition
			(
				{
					centerPos.x,
					centerPos.y + std::sin(animTimer_ * data.animSpec.corePulseSpeed) * data.animSpec.corePulseAmp,
					ZERO_F
				}
			);
			pMainCore_->SetRotation(Quaternion::Identity);
			pMainCore_->SetSize(ONE_F, ONE_F);
			pMainCore_->SetMulColor({ data.themeColor.x, data.themeColor.y, data.themeColor.z, focus });
		}


		void ChamberAnimator::UpdateHardAnim(const Vector2& centerPos, float focus, const DifficultyVisualData& data)
		{
			/*----------------------------------------------------------------------*/
			/* Phase 1：破裂前（通常ドクロ＋ヒビ発光が徐々に強まり震える）          */
			/*----------------------------------------------------------------------*/
			if (hardSeqTimer_ < HARD_BURST_SEC)
			{
				const float crackRate = (std::max)(ZERO_F, (hardSeqTimer_ - HARD_CRACK_START_SEC) / (HARD_BURST_SEC - HARD_CRACK_START_SEC));
				shakeX_ = std::sin(hardSeqTimer_ * HARD_PRE_SHAKE_FREQ) * HARD_PRE_SHAKE_AMP * crackRate;
				shakeY_ = std::cos(hardSeqTimer_ * HARD_PRE_SHAKE_FREQ) * HARD_PRE_SHAKE_AMP * HALF * crackRate;

				pHardSkullBase_->SetIsDraw(true);
				pHardSkullBase_->SetPosition({ centerPos.x + shakeX_, centerPos.y + shakeY_, ZERO_F });
				pHardSkullBase_->SetRotation(Quaternion::Identity);
				pHardSkullBase_->SetSize(ONE_F, ONE_F);
				pHardSkullBase_->SetMulColor({ data.themeColor.x, data.themeColor.y, data.themeColor.z, focus });

				if (crackRate > ZERO_F)
				{
					pHardCrackGlow_->SetIsDraw(true);
					pHardCrackGlow_->SetPosition({ centerPos.x + shakeX_, centerPos.y + shakeY_, ZERO_F });
					pHardCrackGlow_->SetRotation(Quaternion::Identity);
					pHardCrackGlow_->SetSize(ONE_F, ONE_F);
					pHardCrackGlow_->SetMulColor({ ONE_F, ONE_F, ONE_F, crackRate * focus });
				}
				return;
			}

			/*----------------------------------------------------------------------*/
			/* Phase 2：破裂後（下半分ドクロ＋頭頂吹き飛び＋閃光＋破片）            */
			/*----------------------------------------------------------------------*/
			const float afterBurst = hardSeqTimer_ - HARD_BURST_SEC;

			/* 破裂直後の衝撃ブレ（すぐ収束する）。*/
			const float impactFade = (std::max)(ZERO_F, ONE_F - afterBurst / HARD_BURST_FLASH_DUR);
			shakeX_ = std::sin(afterBurst * HARD_PRE_SHAKE_FREQ) * (HARD_PRE_SHAKE_AMP * 1.8f) * impactFade;
			shakeY_ = std::cos(afterBurst * HARD_PRE_SHAKE_FREQ) * HARD_PRE_SHAKE_AMP * impactFade;

			/* 割れた下半分ドクロ（わずかに脈動・Hard色に染める）。*/
			const float bottomScale = ONE_F + std::sin(afterBurst * HARD_SOUL_FLOAT_SPEED) * 0.02f;
			pHardSkullBottom_->SetIsDraw(true);
			pHardSkullBottom_->SetPosition({ centerPos.x + shakeX_, centerPos.y + shakeY_, ZERO_F });
			pHardSkullBottom_->SetRotation(Quaternion::Identity);
			pHardSkullBottom_->SetSize(bottomScale, bottomScale);
			pHardSkullBottom_->SetMulColor({ data.themeColor.x, data.themeColor.y, data.themeColor.z, focus });

			/* 頭頂パーツが回転しながら吹き飛んで消える（Hard色に染める）。*/
			if (afterBurst < HARD_TOP_FLY_DUR)
			{
				const float t = EaseOutCubic(afterBurst / HARD_TOP_FLY_DUR);
				workRot_.SetRotationDegZ(t * HARD_TOP_ROT_DEG);
				pHardSkullTop_->SetIsDraw(true);
				pHardSkullTop_->SetPosition({ centerPos.x + t * HARD_TOP_FLY_X, centerPos.y + t * HARD_TOP_FLY_Y, ZERO_F });
				pHardSkullTop_->SetRotation(workRot_);
				pHardSkullTop_->SetSize(ONE_F + t * 0.1f, ONE_F + t * 0.1f);
				pHardSkullTop_->SetMulColor({ data.themeColor.x, data.themeColor.y, data.themeColor.z, (ONE_F - t) * focus });
			}

			/* 破裂瞬間の閃光フラッシュ。*/
			if (afterBurst < HARD_BURST_FLASH_DUR)
			{
				const float t = afterBurst / HARD_BURST_FLASH_DUR;
				const float flashScale = 0.7f + EaseOutCubic(t) * 0.8f;
				pHardBurstFlash_->SetIsDraw(true);
				pHardBurstFlash_->SetPosition({ centerPos.x, centerPos.y + 35.0f, ZERO_F });
				pHardBurstFlash_->SetRotation(Quaternion::Identity);
				pHardBurstFlash_->SetSize(flashScale, flashScale);
				pHardBurstFlash_->SetMulColor({ ONE_F, ONE_F, ONE_F, (ONE_F - t) * focus });
			}

			/* 飛び散る破片。*/
			if (afterBurst < HARD_SHARDS_DUR)
			{
				const float t = EaseOutCubic(afterBurst / HARD_SHARDS_DUR);
				const float shardScale = ONE_F + t * HARD_SHARDS_EXPAND;
				pHardSkullShards_->SetIsDraw(true);
				pHardSkullShards_->SetPosition({ centerPos.x, centerPos.y + 30.0f + t * 25.0f, ZERO_F });
				pHardSkullShards_->SetRotation(Quaternion::Identity);
				pHardSkullShards_->SetSize(shardScale, shardScale);
				pHardSkullShards_->SetMulColor({ ONE_F, ONE_F, ONE_F, (ONE_F - t) * focus });
			}

			/*----------------------------------------------------------------------*/
			/* Phase 3：頭頂から立ち上り揺らぎ続ける魂・軌跡・火の粉粒子            */
			/*----------------------------------------------------------------------*/
			const float emerge = EaseOutCubic((std::min)(ONE_F, afterBurst / HARD_SOUL_EMERGE_DUR));
			const float floatY = std::sin(afterBurst * HARD_SOUL_FLOAT_SPEED) * HARD_SOUL_FLOAT_AMP;
			const float swayX = std::cos(afterBurst * (HARD_SOUL_FLOAT_SPEED * 0.7f)) * HARD_SOUL_SWAY_AMP;

			/* 魂の炎軌跡（奥で少し大きく脈動）。*/
			const float trailScale = (0.85f + 0.15f * emerge) + std::sin(afterBurst * (HARD_SOUL_FLOAT_SPEED * 1.3f)) * 0.06f;
			pHardSoulTrail_->SetIsDraw(true);
			pHardSoulTrail_->SetPosition({ centerPos.x - swayX * HALF, centerPos.y + HARD_SOUL_OFFSET_Y * emerge + floatY * 0.6f, ZERO_F });
			pHardSoulTrail_->SetRotation(Quaternion::Identity);
			pHardSoulTrail_->SetSize(trailScale, trailScale * emerge);
			pHardSoulTrail_->SetMulColor({ ONE_F, ONE_F, ONE_F, 0.85f * emerge * focus });

			/* 立ち上る白い魂本体。*/
			const float soulScaleX = ONE_F + std::sin(afterBurst * HARD_SOUL_FLOAT_SPEED) * 0.04f;
			const float soulScaleY = emerge * (ONE_F + std::cos(afterBurst * HARD_SOUL_FLOAT_SPEED) * 0.05f);
			pHardSoulMain_->SetIsDraw(true);
			pHardSoulMain_->SetPosition({ centerPos.x + swayX, centerPos.y + HARD_SOUL_OFFSET_Y * emerge + floatY, ZERO_F });
			pHardSoulMain_->SetRotation(Quaternion::Identity);
			pHardSoulMain_->SetSize(soulScaleX, soulScaleY);
			pHardSoulMain_->SetMulColor({ ONE_F, ONE_F, ONE_F, emerge * focus });

			/* 舞い上がる火の粉粒子（ループ）。*/
			const float pRate = std::fmod(afterBurst, HARD_PARTICLE_CYCLE) / HARD_PARTICLE_CYCLE;
			const float pAlpha = (std::min)(ONE_F, pRate / 0.2f) * (ONE_F - pRate) * focus;
			pHardSoulParticles_->SetIsDraw(true);
			pHardSoulParticles_->SetPosition({ centerPos.x, centerPos.y + pRate * HARD_PARTICLE_RISE_Y, ZERO_F });
			pHardSoulParticles_->SetRotation(Quaternion::Identity);
			pHardSoulParticles_->SetSize(ONE_F + pRate * 0.15f, ONE_F + pRate * 0.15f);
			pHardSoulParticles_->SetMulColor({ ONE_F, ONE_F, ONE_F, pAlpha });

			/* 周囲へ舞い上がるひし形火の粉（sparks）。*/
			workRot_.SetRotationDegZ(DEG_DIAMOND_OFFSET);
			for (int i = 0; i < HARD_SPARK_COUNT; ++i)
			{
				const float stepOffset = static_cast<float>(i) * (HARD_SPARK_CYCLE_SEC / static_cast<float>(HARD_SPARK_COUNT));
				sparkRate_ = std::fmod(afterBurst + stepOffset, HARD_SPARK_CYCLE_SEC) / HARD_SPARK_CYCLE_SEC;
				sparkAngle_ = (static_cast<float>(i) / static_cast<float>(HARD_SPARK_COUNT)) * TWO_PI + sparkRate_;
				sparkDist_ = HARD_SPARK_START_RADIUS + EaseOutCubic(sparkRate_) * HARD_SPARK_FLY_DIST;
				sparkSize_ = HARD_SPARK_MIN_SCALE + (static_cast<float>(i % HARD_SPARK_SCALE_MOD) * HALF) * HARD_SPARK_SCALE_VAR;

				hardSparks_[i]->SetIsDraw(true);
				hardSparks_[i]->SetPosition
				(
					{
						centerPos.x + std::cos(sparkAngle_) * sparkDist_,
						centerPos.y + std::sin(sparkAngle_) * sparkDist_ + sparkRate_ * HARD_SPARK_RISE_Y,
						ZERO_F
					}
				);
				hardSparks_[i]->SetRotation(workRot_);
				hardSparks_[i]->SetSize(sparkSize_ * (ONE_F - sparkRate_ * HALF), sparkSize_ * (ONE_F - sparkRate_ * HALF));
				hardSparks_[i]->SetMulColor({ ONE_F, ONE_F, ONE_F, (ONE_F - sparkRate_) * focus });
			}
		}


		void ChamberAnimator::UpdateLunaticAnim(const Vector2& centerPos, float focus, const DifficultyVisualData& data)
		{
			/* 1. 骸骨本体：毎フレーム数pxの小刻みな微振動オフセットを算出する。*/
			shakeX_ = (std::sin(animTimer_ * LUNA_SHAKE_FREQ_A) + std::cos(animTimer_ * LUNA_SHAKE_FREQ_B)) * HALF * LUNA_MICRO_SHAKE_AMP_X;
			shakeY_ = (std::cos(animTimer_ * LUNA_SHAKE_FREQ_C) + std::sin(animTimer_ * LUNA_SHAKE_FREQ_D)) * HALF * LUNA_MICRO_SHAKE_AMP_Y;

			pLunaticSkullBase_->SetIsDraw(true);
			pLunaticSkullBase_->SetPosition({ centerPos.x + shakeX_, centerPos.y + shakeY_, ZERO_F });
			pLunaticSkullBase_->SetRotation(Quaternion::Identity);
			pLunaticSkullBase_->SetSize(ONE_F, ONE_F);
			pLunaticSkullBase_->SetMulColor({ ONE_F, ONE_F, ONE_F, focus });

			/* 2. 有刺鉄線：ドクン・ドクンの心拍周期に合わせて 0.96～1.04 で脈動させる。*/
			const float beatRate = std::fmod(animTimer_, LUNA_HEARTBEAT_CYCLE) / LUNA_HEARTBEAT_CYCLE;
			float pulse = ZERO_F;
			if (beatRate < 0.16f)
				pulse = std::sin((beatRate / 0.16f) * PI);
			else if (beatRate >= 0.22f && beatRate < 0.36f)
				pulse = std::sin(((beatRate - 0.22f) / 0.14f) * PI) * 0.65f;

			const float thornsScale = LUNA_THORNS_SCALE_MIN + (LUNA_THORNS_SCALE_MAX - LUNA_THORNS_SCALE_MIN) * pulse;
			pLunaticSkullThorns_->SetIsDraw(true);
			pLunaticSkullThorns_->SetPosition({ centerPos.x + shakeX_ * HALF, centerPos.y + shakeY_ * HALF, ZERO_F });
			pLunaticSkullThorns_->SetRotation(Quaternion::Identity);
			pLunaticSkullThorns_->SetSize(thornsScale, thornsScale);
			pLunaticSkullThorns_->SetMulColor({ ONE_F, ONE_F, ONE_F, focus });
		}
	}
}