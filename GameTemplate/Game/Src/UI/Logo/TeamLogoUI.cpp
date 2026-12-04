/**
 * @file    TeamLogoUI.cpp
 * @brief   起動ロゴ「Gremory Games」の2Dアニメーション演出クラスの実装。
 * @author  Yamaguchi Hayato
 * @date    2026/12/04: 新規作成日。
 */
#include "stdafx.h"
#include "TeamLogoUI.h"
#include "src/UI/InGame/UIBase.h"
#include <algorithm>
#include <cmath>

namespace
{
	/*--------------------------------------------------------------------------*/
	/* 画面・アセット基準サイズ定数                                             */
	/*--------------------------------------------------------------------------*/
	const float SRC_W = 2061.0f;					//!< 元PSD/DDS画像のキャンバス横幅（px）。
	const float SRC_H = 2023.0f;					//!< 元PSD/DDS画像のキャンバス縦幅（px）。
	const float DRAW_H = 1120.0f;					//!< 画面上でのロゴ基準描画高さ（px）。
	const float DRAW_W = DRAW_H * (SRC_W / SRC_H);	//!< 元画像の縦横比を維持したロゴ基準描画幅（px）。
	const float SCREEN_W = 1920.0f;					//!< 基準スクリーン横幅（px）。
	const float SCREEN_H = 1080.0f;					//!< 基準スクリーン縦幅（px）。
	const float MAX_DELTA_TIME = 0.05f;				//!< ロード直後のフレーム落ちで演出が飛ぶのを防ぐデルタタイム上限（秒）。

	/*--------------------------------------------------------------------------*/
	/* テクスチャリソースパス                                                   */
	/*--------------------------------------------------------------------------*/
	const char* PATH_WHITE = "Assets/sprite/white.dds";						//!< 単色矩形描画用の白テクスチャ。
	const char* PATH_TEXT = "Assets/image/logoAnimation/logo_text.DDS";		//!< チーム名文字テクスチャ。
	const char* PATH_WAVE = "Assets/image/logoAnimation/logo_wave.DDS";		//!< 心電図波形テクスチャ。
	const char* PATH_JAW = "Assets/image/logoAnimation/logo_jaw.DDS";		//!< 下あごテクスチャ。
	const char* PATH_SKULL = "Assets/image/logoAnimation/logo_skull.DDS";	//!< 頭蓋骨本体テクスチャ。
	const char* PATH_EYES = "Assets/image/logoAnimation/logo_eyes.DDS";		//!< 両目テクスチャ。

	/*--------------------------------------------------------------------------*/
	/* ピボット・関節座標比率定数                                               */
	/*--------------------------------------------------------------------------*/
	/* 全ロゴパーツは画像中央ピボットで原点配置し、関節支点のみ数学計算で回転させて初期位置ズレを防ぐ。*/
	const Vector2 PIVOT_CENTER = { 0.50f, 0.50f };		//!< 画像中央基準ピボット。
	const Vector2 PIVOT_LEFT_EDGE = { 1.00f, 0.50f };	//!< 右端基準ピボット（左方向へスケール伸長させる用）。
	const Vector2 PIVOT_RIGHT_EDGE = { 0.00f, 0.50f };	//!< 左端基準ピボット（右方向へスケール伸長させる用）。

	/* 画像中心(0,0)を基準とした各関節の相対位置比率（X:右が正, Y:上が正）。*/
	const Vector2 SKULL_NECK_RATIO = { 0.035f, -0.055f };	//!< 首の付け根位置（頭蓋骨・目の回転支点）。
	const Vector2 JAW_JOINT_RATIO = { 0.048f, -0.025f };	//!< 右後ろの顎関節位置（下あごの回転支点）。

	/*--------------------------------------------------------------------------*/
	/* 骸骨モーション角度パラメータ（Z軸回転：正＝反時計回り、負＝時計回り）    */
	/*--------------------------------------------------------------------------*/
	const float SKULL_TILT_MAX_RAD = -0.115f;	//!< 爆笑時の頭蓋骨の最大仰け反り角（時計回り＝後ろへ傾く）。
	const float JAW_OPEN_MAX_RAD = 0.31f;		//!< 下あごの最大開き角（反時計回り＝口が下方向へ開く）。

	/* 汎用トランスフォーム初期値。*/
	const Vector3 ORIGIN = Vector3::Zero;				//!< 原点座標 (0, 0, 0)。
	const Vector3 SCALE_ONE = Vector3::One;				//!< 等倍スケール (1, 1, 1)。
	const Vector3 SCALE_ZERO_X = { 0.0f, 1.0f, 1.0f };	//!< 横幅0の初期スケール（水平ライン伸長前）。

	/*--------------------------------------------------------------------------*/
	/* タイムライン区間定数（総再生時間：5.45秒）                               */
	/*--------------------------------------------------------------------------*/
	const float FADE_IN_SEC = 0.45f;					//!< 開始暗転からのフェードイン所要時間（秒）。
	const float EYE_GLOW_START = 0.50f;					//!< 紫の目がネオン発光を開始する時刻（秒）。
	const float LAUGH_START_SEC = 1.40f;				//!< 笑いモーション開始時刻（第1段階：軽快な笑い）。
	const float LAUGH_MID_SEC = 2.15f;					//!< 笑いモーション中盤時刻（第2段階：笑いをこらえる溜め）。
	const float LAUGH_CLIMAX_SEC = 2.95f;				//!< 笑いモーション後半時刻（第3段階：仰け反り大笑い）。
	const float LAUGH_END_SEC = 4.65f;					//!< 笑いモーション終了・閉口時刻（秒）。
	const float LINE_GROW_START = 1.60f;				//!< 心電図から左右へ水平ラインが伸び始める時刻（秒）。
	const float WAVE_GLOW_START = 2.10f;				//!< 心電図と水平ラインがピンク発光し始める時刻（秒）。
	const float HOLD_END_SEC = 4.90f;					//!< 本編表示終了・フェードアウト開始時刻（秒）。
	const float FADE_OUT_SEC = 0.55f;					//!< 暗転へのフェードアウト所要時間（秒）。
	const float TOTAL_SEC = HOLD_END_SEC + FADE_OUT_SEC;//!< 演出全体の総再生時間（秒）。

	/*--------------------------------------------------------------------------*/
	/* 乗算カラー・発光色定数                                                   */
	/*--------------------------------------------------------------------------*/
	const Vector4 BG_COLOR = { 0.02f, 0.01f, 0.03f, 1.0f };			//!< 背景の深いダークパープル。
	const Vector4 SKULL_BASE_COLOR = { 1.35f, 1.20f, 1.55f, 1.0f };	//!< 黒背景でも紫輪郭が沈まないよう持ち上げた頭蓋骨基本色。
	const Vector4 WAVE_BASE_COLOR = { 1.30f, 1.10f, 1.55f, 1.0f };	//!< 消灯時の心電図基本色。
	const Vector4 GLOW_PINK_HIDDEN = { 1.00f, 0.20f, 0.90f, 0.0f };	//!< 点灯前の透明ピンク発光色。
	const Vector4 FADE_BLACK_OPAQUE = { 0.00f, 0.00f, 0.00f, 1.0f };//!< 完全暗転時の黒幕カラー。

	/*--------------------------------------------------------------------------*/
	/* 心電図の水平ライン配置・伸長定数                                         */
	/*--------------------------------------------------------------------------*/
	const float WAVE_LINE_Y = -DRAW_H * 0.047f;			//!< 心電図ベースラインのY座標（px）。
	const float WAVE_LEFT_START_X = -DRAW_W * 0.182f;	//!< 左側心電図の外端X座標（ここから左へ伸びる）。
	const float WAVE_RIGHT_START_X = DRAW_W * 0.192f;	//!< 右側心電図の外端X座標（ここから右へ伸びる）。
	const float WAVE_LINE_MAX_LEN = 520.0f;				//!< 水平ラインの最大伸長長さ（px）。
	const float WAVE_LINE_THICK = 3.5f;					//!< 水平ラインの太さ（px）。

	/**
	 * @brief  値を [minVal, maxVal] の範囲にクランプする。
	 * @param  value  対象の値。
	 * @param  minVal 下限値。
	 * @param  maxVal 上限値。
	 * @return 範囲内に収められた値。
	 */
	float Clamp(float value, float minVal, float maxVal)
	{
		return (std::max)(minVal, (std::min)(value, maxVal));
	}

	/**
	 * @brief  値を [0.0f, 1.0f] の範囲にクランプする。
	 * @param  value 対象の値。
	 * @return 0.0f ～ 1.0f に収められた値。
	 */
	float Clamp01(float value)
	{
		return Clamp(value, 0.0f, 1.0f);
	}

	/**
	 * @brief  2つの Vector2 を成分ごとに加算する。
	 * @param  a 左辺ベクトル。
	 * @param  b 右辺ベクトル。
	 * @return 加算結果の Vector2。
	 */
	Vector2 AddVec2(const Vector2& a, const Vector2& b)
	{
		return Vector2(a.x + b.x, a.y + b.y);
	}

	/**
	 * @brief  Z軸まわりの回転クォータニオンを生成する。
	 * @param  rad 回転角（ラジアン。正＝反時計回り、負＝時計回り）。
	 * @return 生成された Quaternion。
	 */
	Quaternion MakeRotZ(float rad)
	{
		Quaternion q;
		q.SetRotation(Vector3::AxisZ, rad);
		return q;
	}

	/**
	 * @brief  任意の2D座標を、指定した支点（pivot）を中心に反時計回りへ回転させる。
	 * @details MakeRotZ と回転方向（Y上向き・反時計回り正）を一致させることで、関節位置のズレを防ぐ。
	 * @param  point 回転させる元の2D座標。
	 * @param  pivot 回転の中心となる支点座標。
	 * @param  rad   回転角（ラジアン）。
	 * @return 回転後の2D座標。
	 */
	Vector2 RotateAroundPivot(const Vector2& point, const Vector2& pivot, float rad)
	{
		float dx = point.x - pivot.x;
		float dy = point.y - pivot.y;
		float c = std::cosf(rad);
		float s = std::sinf(rad);
		float rx = dx * c - dy * s;
		float ry = dx * s + dy * c;
		return Vector2(pivot.x + rx, pivot.y + ry);
	}

	/**
	 * @brief  笑い声の呼吸リズムを模した非対称の鼓動波形（0.0～1.0）を返す。
	 * @details 単純なサイン波の機械的な往復を避けるため、素早く開いて頂点で一瞬タメを作るイージングを掛ける。
	 * @param  phaseRad 位相角（ラジアン）。
	 * @return 0.0f（閉）〜 1.0f（最大開口）の鼓動係数。
	 */
	float CalcLaughBeat(float phaseRad)
	{
		float s = 0.5f - 0.5f * std::cosf(phaseRad);
		return 1.0f - (1.0f - s) * (1.0f - s);
	}

	/**
	 * @brief  経過時間から笑いモーションの3パラメータ（開口率・仰け反り率・振動率）を算出する。
	 * @details 「軽快な2回の笑い → 息継ぎの溜め → 仰け反り大笑い」の3段階で感情の緩急をつける。
	 * @param  time         現在の経過時間（秒）。
	 * @param  outOpen      [out] 下あごの開き率（0.0～1.0）。
	 * @param  outHeadTilt  [out] 頭蓋骨の後ろへの仰け反り率（0.0～1.0）。
	 * @param  outHeadShake [out] 笑い声に伴う小刻みなバウンド振動率（0.0～1.0）。
	 */
	void CalcLaughState(float time, float& outOpen, float& outHeadTilt, float& outHeadShake)
	{
		outOpen = 0.0f;
		outHeadTilt = 0.0f;
		outHeadShake = 0.0f;

		/* 笑い区間外はすべて静止状態とする。*/
		if (time < LAUGH_START_SEC || time >= LAUGH_END_SEC)
			return;

		/* 第1段階：ニヤッと口を開けて「ハハッ！」と軽快に笑う導入部。*/
		if (time < LAUGH_MID_SEC)
		{
			float t1 = time - LAUGH_START_SEC;
			float envIn = Clamp01(t1 / 0.12f);
			float beat1 = CalcLaughBeat(t1 * 16.5f);
			outOpen = envIn * (0.18f + 0.52f * beat1);
			outHeadTilt = envIn * (0.42f + 0.28f * beat1);
			outHeadShake = envIn * beat1;
			return;
		}

		/* 第2段階：半開きのまま細かく震えて笑いをこらえる溜め区間。*/
		if (time < LAUGH_CLIMAX_SEC)
		{
			float t2 = time - LAUGH_MID_SEC;
			float micro = CalcLaughBeat(t2 * 24.0f);
			outOpen = 0.14f + 0.08f * micro;
			outHeadTilt = 0.34f + 0.06f * micro;
			outHeadShake = 0.15f * micro;
			return;
		}

		/* 第3段階：頭を後ろへ大きく仰け反らせ、大きな開閉＋高周波の震えで大笑いするクライマックス。*/
		float t3 = time - LAUGH_CLIMAX_SEC;
		float envIn = Clamp01(t3 / 0.14f);
		float envOut = Clamp01((LAUGH_END_SEC - time) / 0.16f);
		float env = envIn * envOut;

		float bigWave = CalcLaughBeat(t3 * 11.5f);
		float chatter = CalcLaughBeat(t3 * 30.0f);
		outOpen = env * Clamp01(0.52f + 0.34f * bigWave + 0.14f * chatter);
		outHeadTilt = env * (0.76f + 0.24f * bigWave);
		outHeadShake = env * (0.45f * bigWave + 0.55f * chatter);
	}
}


namespace nsApp
{
	namespace nsUI
	{
		namespace
		{
			/**
			 * @brief  UICanvas 上に ImageUI レイヤーを生成し、初期パラメータを一括設定するヘルパー関数。
			 * @param  canvas 親となる UICanvas ポインタ。
			 * @param  path   読み込む DDS テクスチャのファイルパス。
			 * @param  width  描画横幅（px）。
			 * @param  height 描画縦幅（px）。
			 * @param  pos    初期ローカル座標。
			 * @param  scale  初期ローカルスケール。
			 * @param  pivot  ピボット比率（0.0～1.0）。
			 * @param  color  初期乗算カラー（RGBA）。
			 * @return 生成・初期化済みの ImageUI ポインタ。
			 */
			ImageUI* CreateImageLayer(UICanvas* canvas, const char* path, float width, float height, const Vector3& pos, const Vector3& scale, const Vector2& pivot, const Vector4& color)
			{
				ImageUI* ui = canvas->CreateUI<ImageUI>();
				ui->Initialize(path, width, height, pos, scale, Quaternion::Identity);
				ui->SetPivot(pivot);
				ui->SetMulColor(color);
				return ui;
			}
		}


		bool TeamLogoUI::Start()
		{
			BuildLayers();
			ApplyTimeline();
			canvas_->Update();
			return true;
		}


		void TeamLogoUI::BuildLayers()
		{
			canvas_ = std::make_unique<UICanvas>();
			canvas_->transform_.localPosition_ = ORIGIN;
			UICanvas* c = canvas_.get();

			/* 0. 最背面：ダーク背景。*/
			backdrop_ = CreateImageLayer(c, PATH_WHITE, SCREEN_W, SCREEN_H, ORIGIN, SCALE_ONE, PIVOT_CENTER, BG_COLOR);

			/* 1. 心電図の左右端から外側へ伸びる水平ライン。*/
			waveLineLeft_ = CreateImageLayer(c, PATH_WHITE, 1.0f, WAVE_LINE_THICK, Vector3(WAVE_LEFT_START_X, WAVE_LINE_Y, 0.0f), SCALE_ZERO_X, PIVOT_LEFT_EDGE, WAVE_BASE_COLOR);
			waveLineRight_ = CreateImageLayer(c, PATH_WHITE, 1.0f, WAVE_LINE_THICK, Vector3(WAVE_RIGHT_START_X, WAVE_LINE_Y, 0.0f), SCALE_ZERO_X, PIVOT_RIGHT_EDGE, WAVE_BASE_COLOR);

			/* 2. 心電図のピンク発光レイヤー（フチの二重見えを防ぐため等倍で重ねる）。*/
			waveGlow_ = CreateImageLayer(c, PATH_WAVE, DRAW_W, DRAW_H, ORIGIN, SCALE_ONE, PIVOT_CENTER, GLOW_PINK_HIDDEN);

			/* 3. ロゴ本体（文字 → 心電図 → 下あご → 頭蓋骨の順に手前へ重ねる）。*/
			text_ = CreateImageLayer(c, PATH_TEXT, DRAW_W, DRAW_H, ORIGIN, SCALE_ONE, PIVOT_CENTER, Vector4::White);
			wave_ = CreateImageLayer(c, PATH_WAVE, DRAW_W, DRAW_H, ORIGIN, SCALE_ONE, PIVOT_CENTER, WAVE_BASE_COLOR);
			jaw_ = CreateImageLayer(c, PATH_JAW, DRAW_W, DRAW_H, ORIGIN, SCALE_ONE, PIVOT_CENTER, SKULL_BASE_COLOR);
			skull_ = CreateImageLayer(c, PATH_SKULL, DRAW_W, DRAW_H, ORIGIN, SCALE_ONE, PIVOT_CENTER, SKULL_BASE_COLOR);

			/* 4. 紫の目（エッジ枠ズレを防ぐため等倍で2層重ねて発光させる）。*/
			eyesGlow_ = CreateImageLayer(c, PATH_EYES, DRAW_W, DRAW_H, ORIGIN, SCALE_ONE, PIVOT_CENTER, GLOW_PINK_HIDDEN);
			eyes_ = CreateImageLayer(c, PATH_EYES, DRAW_W, DRAW_H, ORIGIN, SCALE_ONE, PIVOT_CENTER, SKULL_BASE_COLOR);

			/* 5. 最前面：フェードイン・フェードアウト用の黒幕。*/
			fade_ = CreateImageLayer(c, PATH_WHITE, SCREEN_W, SCREEN_H, ORIGIN, SCALE_ONE, PIVOT_CENTER, FADE_BLACK_OPAQUE);
		}


		void TeamLogoUI::ApplyTimeline()
		{
			UpdateFade();
			UpdateEyeGlow();
			UpdateLaughMotion();
			UpdateWaveEffect();
		}


		void TeamLogoUI::UpdateFade()
		{
			float fadeAlpha = 0.0f;
			if (time_ < FADE_IN_SEC)
			{
				/* 開始直後：黒幕を徐々に透明にしてロゴを浮かび上がらせる。*/
				fadeAlpha = 1.0f - (time_ / FADE_IN_SEC);
			}
			else if (time_ >= HOLD_END_SEC)
			{
				/* 終了前：黒幕を徐々に不透明にして暗転させる。*/
				fadeAlpha = (time_ - HOLD_END_SEC) / FADE_OUT_SEC;
			}
			fade_->SetMulColor({ 0.0f, 0.0f, 0.0f, Clamp01(fadeAlpha) });
		}


		void TeamLogoUI::UpdateEyeGlow()
		{
			/* 点灯時刻前は発光をオフにし、頭蓋骨と同じ基本色にしておく。*/
			if (time_ < EYE_GLOW_START)
			{
				eyesGlow_->SetMulColor(GLOW_PINK_HIDDEN);
				eyes_->SetMulColor(SKULL_BASE_COLOR);
				return;
			}

			/* 点灯後は 0.25 秒で立ち上がり、以降わずかに脈動しながら輝き続ける。*/
			float glowIn = Clamp01((time_ - EYE_GLOW_START) / 0.25f);
			float pulse = glowIn * (0.92f + 0.08f * std::sinf(time_ * 9.0f));

			eyesGlow_->SetMulColor({ 1.00f, 0.15f, 0.90f, pulse * 0.65f });
			eyes_->SetMulColor({ 1.35f + pulse * 0.95f, 1.10f + pulse * 0.50f, 1.55f + pulse * 0.95f, 1.0f });
		}


		void TeamLogoUI::UpdateLaughMotion()
		{
			float open = 0.0f;
			float headTilt = 0.0f;
			float headShake = 0.0f;
			CalcLaughState(time_, open, headTilt, headShake);

			float skullRad = headTilt * SKULL_TILT_MAX_RAD;
			float jawOpenRad = open * JAW_OPEN_MAX_RAD;
			Vector2 skullMove(headTilt * 5.0f + headShake * 2.5f, headTilt * 8.0f + headShake * 4.5f);
			Vector2 jawSlide(open * 3.5f, -open * 5.5f);

			/* 首の付け根と顎関節の初期ピクセル座標を算出する。*/
			Vector2 neckPivot(SKULL_NECK_RATIO.x * DRAW_W, SKULL_NECK_RATIO.y * DRAW_H);
			Vector2 jawJointInit(JAW_JOINT_RATIO.x * DRAW_W, JAW_JOINT_RATIO.y * DRAW_H);

			/* 頭蓋骨と目：首の付け根を支点に後ろへ仰け反らせ、バウンド移動を加える（目は頭と完全同期）。*/
			Vector2 skullCenter = AddVec2(RotateAroundPivot(Vector2::Zero, neckPivot, skullRad), skullMove);
			Vector3 skullPos(skullCenter.x, skullCenter.y, 0.0f);
			Quaternion skullRot = MakeRotZ(skullRad);

			skull_->transform_.localPosition_ = skullPos;
			skull_->transform_.localRotation_ = skullRot;
			eyes_->transform_.localPosition_ = skullPos;
			eyes_->transform_.localRotation_ = skullRot;
			eyesGlow_->transform_.localPosition_ = skullPos;
			eyesGlow_->transform_.localRotation_ = skullRot;

			/* 下あご：頭の回転・移動に追従した現在の顎関節を支点にして、口を下方向へ開く。*/
			Vector2 currentJawJoint = AddVec2(RotateAroundPivot(jawJointInit, neckPivot, skullRad), skullMove);
			Vector2 jawCenter = AddVec2(RotateAroundPivot(skullCenter, currentJawJoint, jawOpenRad), jawSlide);

			jaw_->transform_.localPosition_ = Vector3(jawCenter.x, jawCenter.y, 0.0f);
			jaw_->transform_.localRotation_ = MakeRotZ(skullRad + jawOpenRad);
		}


		void TeamLogoUI::UpdateWaveEffect()
		{
			/* 左右水平ラインの伸長（イーズアウトで外へ向かってスッと伸びる）。*/
			float lineProgress = Clamp01((time_ - LINE_GROW_START) / 0.55f);
			float lineEase = 1.0f - (1.0f - lineProgress) * (1.0f - lineProgress);
			float lineLen = lineEase * WAVE_LINE_MAX_LEN;

			waveLineLeft_->transform_.localScale_ = Vector3(lineLen, 1.0f, 1.0f);
			waveLineRight_->transform_.localScale_ = Vector3(lineLen, 1.0f, 1.0f);

			/* 発光開始時刻前は基本色のまま維持する。*/
			if (time_ < WAVE_GLOW_START)
			{
				wave_->SetMulColor(WAVE_BASE_COLOR);
				waveGlow_->SetMulColor(GLOW_PINK_HIDDEN);
				waveLineLeft_->SetMulColor(WAVE_BASE_COLOR);
				waveLineRight_->SetMulColor(WAVE_BASE_COLOR);
				return;
			}

			/* 発光開始後は波形本体・発光レイヤー・左右水平ラインをネオンピンクに輝かせる。*/
			float waveGlowIn = Clamp01((time_ - WAVE_GLOW_START) / 0.35f);
			float wavePulse = waveGlowIn * (0.90f + 0.10f * std::sinf(time_ * 11.0f));

			wave_->SetMulColor({ WAVE_BASE_COLOR.x + wavePulse * 0.85f, WAVE_BASE_COLOR.y + wavePulse * 0.25f, WAVE_BASE_COLOR.z + wavePulse * 0.90f, 1.0f });
			waveGlow_->SetMulColor({ 1.00f, 0.25f, 0.92f, wavePulse * 0.65f });

			Vector4 litLineColor = { WAVE_BASE_COLOR.x + wavePulse * 0.95f, WAVE_BASE_COLOR.y + wavePulse * 0.35f, WAVE_BASE_COLOR.z + wavePulse * 1.00f, 1.0f };
			waveLineLeft_->SetMulColor(litLineColor);
			waveLineRight_->SetMulColor(litLineColor);
		}


		void TeamLogoUI::Update()
		{
			/* すでに終了済みなら以降の処理は行わない。*/
			if (finished_)
				return;

			/* スキップ要求があれば即座に終了状態へ移行する。*/
			if (skipRequested_)
			{
				finished_ = true;
				return;
			}

			/* 経過時間を加算し、総再生時間に達したら終了フラグを立てる。*/
			time_ += (std::min)(g_gameTime->GetFrameDeltaTime(), MAX_DELTA_TIME);
			if (time_ >= TOTAL_SEC)
			{
				finished_ = true;
				return;
			}

			/* タイムラインを各レイヤーへ反映してキャンバスを更新する。*/
			ApplyTimeline();
			canvas_->Update();
		}


		void TeamLogoUI::Render(RenderContext& rc)
		{
			if (canvas_ != nullptr)
				canvas_->Render(rc);
		}
	}
}