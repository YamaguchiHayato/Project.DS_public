#include "stdafx.h"
#include "LunaticEffectSprite.h"

namespace
{
	constexpr int DDS_SLOT_PRIMARY = 0;		//!< SpriteInitData::m_ddsFilePath のメインスロット番号。
	constexpr float ZERO_F = 0.0f;			//!< 初期値・ゼロ基準値。
	constexpr float ONE_F = 1.0f;			//!< 等倍スケール・完了率上限値。
}

namespace nsApp
{
	namespace nsUI
	{
		void LunaticEffectSprite::InitEffect(const char* filePath, float w, float h, const char* fxPath, AlphaBlendMode blend)
		{
			/* 拡張定数バッファ（b1）を紐づけてシェーダースプライトを初期化する。*/
			cb_ = EffectCB{};
			mode_ = EnEffectMode::None;

			SpriteInitData initData;
			initData.m_ddsFilePath[DDS_SLOT_PRIMARY] = filePath;
			initData.m_width = static_cast<UINT>(w);
			initData.m_height = static_cast<UINT>(h);
			initData.m_fxFilePath = fxPath;
			initData.m_expandConstantBuffer = &cb_;
			initData.m_expandConstantBufferSize = sizeof(EffectCB);
			initData.m_alphaBlendMode = blend;

			sprite_.Init(initData);
			sprite_.SetMulColor({ ONE_F, ONE_F, ONE_F, ZERO_F });
			sprite_.Update(Vector3::Zero, Quaternion::Identity, Vector3::One, pivot_);
			isActive_ = false;
		}


		void LunaticEffectSprite::SetEffectParam(float timeSec, EnEffectMode mode, float progress, float centerYUv)
		{
			/* モードとシェーダー b1 へ送るパラメータを更新する。*/
			mode_ = mode;
			cb_.timeSec = timeSec;
			cb_.progress = (std::max)(ZERO_F, (std::min)(ONE_F, progress));
			cb_.centerYUv = centerYUv;
		}


		void LunaticEffectSprite::UpdateTransform(const Vector3& pos, const Quaternion& rot, const Vector3& scale, const Vector4& mulColor)
		{
			/* 乗算カラーとトランスフォームをスプライトへ反映する。*/
			sprite_.SetMulColor(mulColor);
			sprite_.Update(pos, rot, scale, pivot_);
		}


		void LunaticEffectSprite::Draw(RenderContext& rc)
		{
			/* 有効時のみ 2D レンダーキューへ描画を登録する。*/
			if (!isActive_)
				return;

			g_renderingEngine->AddRenderObject(this);
		}


		void LunaticEffectSprite::OnRender2D(RenderContext& rc)
		{
			/* 有効時のみスプライトを描画する。*/
			if (!isActive_)
				return;

			sprite_.Draw(rc);
		}
	}
}