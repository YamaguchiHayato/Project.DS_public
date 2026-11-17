#include "stdafx.h"
#include "LoadingCircleSweep.h"


namespace
{
	const char* DEFAULT_FX_PATH = "Assets/shader/Loading/LoadingCircleSweep.fx";	//! 爪ハイライト用。
	const float DEFAULT_CLAW_SHARP = 4.0f;								//! 両端の鋭さ。
	const float DEFAULT_CLAW_GAIN = 1.8f;								//! 初期の明るさ。
	const Vector4 DEFAULT_MUL_COLOR = { 0.7f, 0.95f, 1.0f, 1.0f };		//! 水色寄り。
	const float PI = 3.14159265f;
}


namespace nsApp
{
	namespace nsUI
	{
		void LoadingCircleSweep::Init(const char* filePath, float size, const char* fxPath)
		{
			SpriteInitData initData;

			initData.m_ddsFilePath[0] = filePath;
			initData.m_width = static_cast<UINT>(size);
			initData.m_height = static_cast<UINT>(size);
			initData.m_fxFilePath = (fxPath != nullptr) ? fxPath : DEFAULT_FX_PATH;

			/*
			 * 拡張定数バッファを b1 へ載せる。
			 * UIGaugeArc と同じく、ここを渡さないと SweepCB がシェーダーに届かない。
			 */
			initData.m_expandConstantBuffer = &sweepCB_;
			initData.m_expandConstantBufferSize = sizeof(SweepCB);
			initData.m_alphaBlendMode = AlphaBlendMode_Trans;

			sprite_.Init(initData);

			sweepCB_.sweepT = 0.0f;
			sweepCB_.clawSharp = DEFAULT_CLAW_SHARP;
			sweepCB_.clawGain = DEFAULT_CLAW_GAIN;
			sweepCB_.sweepSpeed = 0.0f;
			sweepTime_ = 0.0f;
			prevEasedT_ = 0.0f;

			SetMulColor(DEFAULT_MUL_COLOR);
		}


		void LoadingCircleSweep::Update(float deltaTime)
		{
			/*
			 * 生の位相 0〜1。
			 * そのあと cos で両端ゆっくり・中央速い加減速にする。
			 */
			sweepTime_ += deltaTime;
			float rawT = 0.0f;
			if (period_ > 0.0f)
				rawT = fmodf(sweepTime_, period_) / period_;

			/* easedT = 0.5 - 0.5*cos(pi*rawT)。端で止まり、中央で速い。*/
			const float easedT = 0.5f - 0.5f * cosf(rawT * PI);
			sweepCB_.sweepT = easedT;

			/*
			 * 速度は (1) sin の解析微分 と (2) 前フレーム差分 の両方を使える。
			 * 見た目の伸縮は正規化した 0〜1 を渡す。
			 *
			 * d(easedT)/d(rawT) = 0.5 * pi * sin(pi*rawT)
			 * 最大は rawT=0.5 のとき 0.5*pi ≈ 1.57
			 */
			const float analyticSpeed = 0.5f * PI * sinf(rawT * PI);	//! 0〜約1.57
			float frameDelta = fabsf(easedT - prevEasedT_);
			/* 周期の折り返しで大きく飛ぶのを抑える。*/
			if (frameDelta > 0.5f)
				frameDelta = 0.0f;
			prevEasedT_ = easedT;

			/* 解析速度を主、差分は念のための平滑。どちらも 0〜1 に正規化。*/
			const float speed01 = analyticSpeed / (0.5f * PI);			//! 0〜1
			sweepCB_.sweepSpeed = speed01;

			sprite_.Update(position_, Quaternion::Identity, scale_, pivot_);
		}


		void LoadingCircleSweep::Draw(RenderContext& rc)
		{
			sprite_.Update(position_, Quaternion::Identity, scale_, pivot_);
			g_renderingEngine->AddRenderObject(this);
		}


		void LoadingCircleSweep::SetPosition(const Vector3& position)
		{
			position_ = position;
		}


		void LoadingCircleSweep::SetMulColor(const Vector4& color)
		{
			sprite_.SetMulColor(color);
		}


		void LoadingCircleSweep::SetClawSharp(float value)
		{
			/* 大きいほど弧の両端が鋭くなる。*/
			sweepCB_.clawSharp = value;
		}


		void LoadingCircleSweep::SetClawGain(float value)
		{
			sweepCB_.clawGain = value;
		}


		void LoadingCircleSweep::SetPeriod(float seconds)
		{
			period_ = seconds;
		}


		void LoadingCircleSweep::OnRender2D(RenderContext& rc)
		{
			sprite_.Draw(rc);
		}
	}
}