#include "stdafx.h"
#include "LivePropSet.h"
#include "LiveStageModel.h"
#include <algorithm>
#include <cmath>

namespace
{
	const float fTwoPi_ = 6.2831853f;			//! 1周(ラジアン)。
	const float fPhaseStep_ = 1.7f;				//! 小物ごとに揺れの位相をずらす量(ラジアン。そろって揺れないように)。
	const float fSwaySpeedRate_ = 0.7f;			//! 首振りの速さ(上下の速さに対する倍率。そろわない方が生き物らしい)。
	/*
	 * 画面の高さに対して、小物がこれより大きく映るときは隠す。
	 * 配布のカメラは小物を知らないので、すぐそばを通ったり、望遠で小物越しに踊り手を撮ったりすると、
	 * 画面いっぱいに白いおばけが映った(2026-11-25 実機。近さだけで判定したら、望遠のカットで残った)。
	 */
	const float fScreenHideRate_ = 0.4f;

	/**
	 * @brief Y 軸まわりに回す四元数。
	 * @param fDegree 角度(度)。
	 */
	DirectX::XMFLOAT4 MakeTurnY(float fDegree)
	{
		const float fHalfRadian = Math::DegToRad(fDegree) * 0.5f;
		return DirectX::XMFLOAT4(0.0f, sinf(fHalfRadian), 0.0f, cosf(fHalfRadian));
	}
}


namespace nsApp
{
	namespace nsScene
	{
		LivePropSet::~LivePropSet()
		{
			/* ゲームを終えるときは描画エンジンが先に無くなるので触らない。*/
			if (g_renderingEngine == nullptr)
				return;

			for (const std::unique_ptr<Prop>& pProp : vecProps_)
			{
				if (pProp->bIsRegistered)
					g_renderingEngine->RemovePMXObject(&pProp->stRender);
			}
		}


		void LivePropSet::Begin(const nsData::WinningLiveStatus& stStatus)
		{
			for (const nsData::LivePropStatus& stPropStatus : stStatus.vecProps_)
			{
				/* 同じファイルは1回だけ読む。読めなかったファイルの小物は置かない。*/
				auto it = stModels_.find(stPropStatus.sModelPath_);
				if (it == stModels_.end())
				{
					std::unique_ptr<PMXModel> pModel = std::make_unique<PMXModel>();
					PMXLoader stLoader;
					stLoader.LoadFromFile(stPropStatus.sModelPath_, *pModel);
					if (pModel->vertices.empty() || pModel->indices.empty())
					{
						DebugPrint("[LivePropSet] 小物を読めないので置かない: %s\n", stPropStatus.sModelPath_.c_str());
						pModel.reset();
					}
					it = stModels_.emplace(stPropStatus.sModelPath_, std::move(pModel)).first;
				}
				if (it->second == nullptr)
					continue;

				std::unique_ptr<Prop> pProp = std::make_unique<Prop>();
				pProp->stStatus = stPropStatus;
				pProp->pModel = it->second.get();
				pProp->fPhase = static_cast<float>(vecProps_.size()) * fPhaseStep_;

				/* モデルを包む球(箱の真ん中から、いちばん遠い頂点まで)。*/
				float afMin[3] = { 1.0e9f, 1.0e9f, 1.0e9f };
				float afMax[3] = { -1.0e9f, -1.0e9f, -1.0e9f };
				for (const PMXVertex& stVertex : pProp->pModel->vertices)
				{
					for (int k = 0; k < 3; k++)
					{
						afMin[k] = (std::min)(afMin[k], stVertex.pos[k]);
						afMax[k] = (std::max)(afMax[k], stVertex.pos[k]);
					}
				}
				const float afCenter[3] = { (afMin[0] + afMax[0]) * 0.5f, (afMin[1] + afMax[1]) * 0.5f, (afMin[2] + afMax[2]) * 0.5f };
				float fRadiusSq = 0.0f;
				for (const PMXVertex& stVertex : pProp->pModel->vertices)
				{
					const float fX = stVertex.pos[0] - afCenter[0], fY = stVertex.pos[1] - afCenter[1], fZ = stVertex.pos[2] - afCenter[2];
					fRadiusSq = (std::max)(fRadiusSq, fX * fX + fY * fY + fZ * fZ);
				}
				pProp->fCenterY = afCenter[1];
				pProp->fRadius = sqrtf(fRadiusSq);
				vecProps_.push_back(std::move(pProp));
			}
		}


		bool LivePropSet::UpdateLoading()
		{
			/* 1フレームに1つずつ、描画の初期化かテクスチャの転送を進める。*/
			for (const std::unique_ptr<Prop>& pProp : vecProps_)
			{
				if (pProp->bIsReady)
					continue;

				if (!pProp->bIsInited)
				{
					RenderTarget& stMainRenderTarget = g_renderingEngine->GetMainRenderTarget();
					pProp->stRender.SetPhysicsEnabled(false);
					pProp->bIsInited = pProp->stRender.Init(*pProp->pModel, stMainRenderTarget.GetColorBufferFormat(), stMainRenderTarget.GetDepthBufferFormat());
					if (!pProp->bIsInited)
					{
						DebugPrint("[LivePropSet] 小物の描画を初期化できない: %s\n", pProp->stStatus.sModelPath_.c_str());
						pProp->bIsReady = true;
					}
					return true;
				}

				if (pProp->stRender.IsLoading())
				{
					pProp->stRender.UpdateLoader();
					return true;
				}

				pProp->stRender.SetMotionBlurEnable(false);
				pProp->stRender.SetRimStrength(0.0f);
				pProp->bIsReady = true;
				return true;
			}
			return false;
		}


		void LivePropSet::ApplyScreens(const std::vector<nsData::LiveStageScreenCue>& vecScreens, float fSecond)
		{
			for (const std::unique_ptr<Prop>& pProp : vecProps_)
			{
				if (pProp->bIsInited && pProp->bIsReady)
					LiveStageModel::ApplyScreensTo(pProp->stRender, vecScreens, fSecond);
			}
		}


		void LivePropSet::Update(float fSecond)
		{
			for (const std::unique_ptr<Prop>& pProp : vecProps_)
			{
				if (!pProp->bIsInited || !pProp->bIsReady)
					continue;

				/* 出ている時間なら、出入りの割合(0〜1)。外なら 0。*/
				const nsData::LivePropStatus& s = pProp->stStatus;
				const float fFade = (std::max)(0.0001f, s.fFadeSecond_);
				float fRate = (std::min)(1.0f, (std::max)(0.0f, (fSecond - s.fStartSecond_) / fFade));
				if (s.fEndSecond_ > 0.0f)
					fRate = (std::min)(fRate, (std::max)(0.0f, (s.fEndSecond_ - fSecond) / fFade));
				/* ふわふわ上下し、首を左右に振る。*/
				const float fAngle = fSecond * s.fBobSpeed_ * fTwoPi_ + pProp->fPhase;
				const DirectX::XMFLOAT3 vPosition(s.afPosition_[0], s.afPosition_[1] + sinf(fAngle) * s.fBobHeight_, s.afPosition_[2]);

				/* 画面に大きく映りすぎるなら隠す(見かけの大きさ = 包む球の見込む角度 ÷ 画角)。*/
				const Vector3 vCenter(vPosition.x, vPosition.y + pProp->fCenterY * s.fScale_, vPosition.z);
				const float fCameraDistance = (g_camera3D->GetPosition() - vCenter).Length();
				const float fRadius = pProp->fRadius * s.fScale_;
				const float fSeenAngle = (fCameraDistance > fRadius) ? 2.0f * asinf(fRadius / fCameraDistance) : 3.1415926f;
				const bool bIsNearCamera = s.bIsHideNear_ && fSeenAngle > fScreenHideRate_ * (std::max)(0.01f, g_camera3D->GetViewAngle());

				const bool bIsShown = fSecond >= s.fStartSecond_ && fRate > 0.0f && !bIsNearCamera;

				if (bIsShown != pProp->bIsRegistered)
				{
					if (bIsShown)
						g_renderingEngine->AddPMXObject(&pProp->stRender);
					else
						g_renderingEngine->RemovePMXObject(&pProp->stRender);
					pProp->bIsRegistered = bIsShown;
				}
				if (!bIsShown)
					continue;

				/* 出入りは大きさで膨らませる・しぼませる(なめらかに)。*/
				const float fGrow = fRate * fRate * (3.0f - 2.0f * fRate);
				const float fTurn = s.fTurnDegree_ + sinf(fAngle * fSwaySpeedRate_) * s.fSwayDegree_;
				pProp->stRender.SetRootTransform(vPosition, MakeTurnY(fTurn), (std::max)(0.001f, s.fScale_ * fGrow));
				pProp->stRender.SetFilter(s.fBrightness_, 0.0f);
				for (const std::string& sName : s.vecGlowMaterials_)
					pProp->stRender.SetMaterialColor(sName, DirectX::XMFLOAT4(s.fGlow_, s.fGlow_, s.fGlow_, 1.0f));
			}
		}
	}
}
