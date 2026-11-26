#include "stdafx.h"
#include "LiveStageModel.h"
#include <algorithm>

namespace
{
	/**
	 * @brief Y 軸まわりに回す四元数。
	 * @param fDegree 角度(度)。
	 */
	DirectX::XMFLOAT4 MakeTurnY(float fDegree)
	{
		/* 四元数はsin・cosに半分の角度を渡す。*/
		const float fHalfRadian = Math::DegToRad(fDegree) * 0.5f;
		return DirectX::XMFLOAT4(0.0f, sinf(fHalfRadian), 0.0f, cosf(fHalfRadian));
	}
}


namespace nsApp
{
	namespace nsScene
	{
		LiveStageModel::~LiveStageModel()
		{
			/* 読んでいる途中で抜けたら、読み終わるのを待つ(読み先のモデルを壊さない)。*/
			if (stLoadThread_.joinable())
				stLoadThread_.join();

			/* ゲームを終えるときは描画エンジンが先に無くなるので触らない。*/
			if (g_renderingEngine == nullptr)
				return;

			if (bIsRegistered_)
				g_renderingEngine->RemovePMXObject(&stRender_);
		}


		void LiveStageModel::Begin(const nsData::WinningLiveStatus& stStatus)
		{
			/* ステージが書かれていなければ何もしない。二度は始めない。*/
			if (bIsBegun_ || stStatus.sStageModelPath_.empty())
				return;

			stStatus_ = stStatus;
			bIsBegun_ = true;
			stLoadThread_ = std::thread([this]()
				{
					PMXLoader stLoader;
					stLoader.LoadFromFile(stStatus_.sStageModelPath_, stModel_);
					bIsModelValid_ = !stModel_.vertices.empty() && !stModel_.indices.empty();
					bIsDiskLoaded_ = true;
				});
		}


		bool LiveStageModel::UpdateLoading()
		{
			if (!bIsBegun_ || bIsDone_)
				return false;

			/* 裏のスレッドが読み終えるまで待つ。*/
			if (!bIsDiskLoaded_)
				return true;

			if (stLoadThread_.joinable())
				stLoadThread_.join();

			if (!bIsModelValid_)
			{
				DebugPrint("[LiveStageModel] ステージを読めないので置かない: %s\n", stStatus_.sStageModelPath_.c_str());
				bIsDone_ = true;
				return false;
			}

			/* 描画を初期化する(動かさないので物理は作らない)。*/
			if (!bIsInited_)
			{
				RenderTarget& stMainRenderTarget = g_renderingEngine->GetMainRenderTarget();
				stRender_.SetPhysicsEnabled(false);
				if (!stRender_.Init(stModel_, stMainRenderTarget.GetColorBufferFormat(), stMainRenderTarget.GetDepthBufferFormat()))
				{
					DebugPrint("[LiveStageModel] ステージの描画を初期化できない: %s\n", stStatus_.sStageModelPath_.c_str());
					bIsDone_ = true;
					return false;
				}
				bIsInited_ = true;
				return true;
			}

			/* テクスチャの転送を、1フレームに1歩ずつ進める。*/
			if (stRender_.IsLoading())
			{
				stRender_.UpdateLoader();
				return true;
			}

			/* 置いて、描画エンジンへ登録する。*/
			const DirectX::XMFLOAT3 vPosition(stStatus_.afStagePosition_[0], stStatus_.afStagePosition_[1], stStatus_.afStagePosition_[2]);
			stRender_.SetRootTransform(vPosition, MakeTurnY(stStatus_.fStageTurnDegree_), stStatus_.fStageScale_);
			stRender_.SetHiddenMaterials(stStatus_.vecStageHiddenMaterials_);
			stRender_.SetMotionBlurEnable(false);
			stRender_.SetRimStrength(0.0f);	/* 縁を白く光らせるのはキャラ用。建物や地面の縁まで光らないように切る。*/
			stRender_.SetFilter(stStatus_.fStageBrightness_, 0.0f);
			g_renderingEngine->AddPMXObject(&stRender_);
			bIsRegistered_ = true;
			bIsDone_ = true;
			return false;
		}


		void LiveStageModel::ApplyHaze(const Vector3& vColor, float fAmount, const nsData::LiveLightStatus& stLightStatus)
		{
			if (!bIsRegistered_)
				return;

			/* 遠く(とステージの奥の高い所)ほど、もやの色に寄る。距離と高さはステージを置いた後の世界の単位。*/
			stRender_.SetHaze(
				DirectX::XMFLOAT4(vColor.x, vColor.y, vColor.z, (std::max)(0.0f, fAmount)),
				DirectX::XMFLOAT4(stLightStatus.fHazeStart_, stLightStatus.fHazeEnd_, stLightStatus.fHazeBottom_, stLightStatus.fHazeTop_));
		}


		void LiveStageModel::ApplyTints(const std::vector<nsData::LiveStageTintCue>& vecTints, float fSecond)
		{
			if (!bIsRegistered_ || vecTints.empty())
				return;

			/*
			 * 材質ごとに、始まっている最後のきっかけ(今)と、その1つ前(前)を探し、fade の間は前の色から今の色へ混ぜる。
			 * 材質の名前は少ないので、きっかけを毎回なめて探す。
			 */
			std::vector<std::string> vecDone;
			for (const nsData::LiveStageTintCue& stAny : vecTints)
			{
				for (const std::string& sName : stAny.vecMaterials_)
				{
					if (std::find(vecDone.begin(), vecDone.end(), sName) != vecDone.end())
						continue;
					vecDone.push_back(sName);

					const nsData::LiveStageTintCue* pCurrent = nullptr;
					const nsData::LiveStageTintCue* pPrev = nullptr;
					for (const nsData::LiveStageTintCue& stCue : vecTints)
					{
						if (stCue.fTime_ > fSecond)
							break;
						if (std::find(stCue.vecMaterials_.begin(), stCue.vecMaterials_.end(), sName) == stCue.vecMaterials_.end())
							continue;
						pPrev = pCurrent;
						pCurrent = &stCue;
					}

					/* まだ始まっていなければ元の色。*/
					Vector3 vColor(1.0f, 1.0f, 1.0f);
					if (pCurrent != nullptr)
					{
						const Vector3 vTo(pCurrent->afColor_[0] * pCurrent->fIntensity_, pCurrent->afColor_[1] * pCurrent->fIntensity_, pCurrent->afColor_[2] * pCurrent->fIntensity_);
						const Vector3 vFrom = (pPrev != nullptr)
							? Vector3(pPrev->afColor_[0] * pPrev->fIntensity_, pPrev->afColor_[1] * pPrev->fIntensity_, pPrev->afColor_[2] * pPrev->fIntensity_)
							: Vector3(1.0f, 1.0f, 1.0f);
						const float fRate = (pCurrent->fFade_ > 0.0f) ? (std::min)(1.0f, (fSecond - pCurrent->fTime_) / pCurrent->fFade_) : 1.0f;
						vColor.Lerp(fRate, vFrom, vTo);
					}
					/* 明るさだけに掛けるかは、今のきっかけで決める(fade の途中では切り替えない)。*/
					const bool bIsLuminance = (pCurrent != nullptr) && pCurrent->bIsLuminance_;
					stRender_.SetMaterialColor(sName, DirectX::XMFLOAT4(vColor.x, vColor.y, vColor.z, 1.0f), bIsLuminance);
				}
			}
		}


		void LiveStageModel::ApplyScreens(const std::vector<nsData::LiveStageScreenCue>& vecScreens, float fSecond)
		{
			if (!bIsRegistered_ || vecScreens.empty())
				return;

			ApplyScreensTo(stRender_, vecScreens, fSecond);
		}


		void LiveStageModel::ApplyScreensTo(PMXRender& stRender, const std::vector<nsData::LiveStageScreenCue>& vecScreens, float fSecond)
		{
			if (vecScreens.empty())
				return;

			stRender.SetScreenTime(fSecond);

			/* 材質ごとに、始まっている最後のきっかけの模様にする(混ぜずに切り替える)。まだ始まっていなければ模様なし。*/
			std::vector<std::string> vecDone;
			for (const nsData::LiveStageScreenCue& stAny : vecScreens)
			{
				for (const std::string& sName : stAny.vecMaterials_)
				{
					if (std::find(vecDone.begin(), vecDone.end(), sName) != vecDone.end())
						continue;
					vecDone.push_back(sName);

					const nsData::LiveStageScreenCue* pCurrent = nullptr;
					for (const nsData::LiveStageScreenCue& stCue : vecScreens)
					{
						if (stCue.fTime_ > fSecond)
							break;
						if (std::find(stCue.vecMaterials_.begin(), stCue.vecMaterials_.end(), sName) != stCue.vecMaterials_.end())
							pCurrent = &stCue;
					}

					PMXRender::MaterialScreen stScreen;
					if (pCurrent != nullptr)
					{
						stScreen.pattern = pCurrent->fPattern_;
						const int iColorCount = (std::min)(4, static_cast<int>(pCurrent->vecColors_.size() / 3));
						stScreen.colorCount = (std::max)(1, iColorCount);
						for (int i = 0; i < 4; i++)
						{
							const int k = (iColorCount > 0) ? (i % iColorCount) * 3 : -1;
							stScreen.colors[i] = (k >= 0)
								? DirectX::XMFLOAT4(pCurrent->vecColors_[k], pCurrent->vecColors_[k + 1], pCurrent->vecColors_[k + 2], 1.0f)
								: DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
						}
						stScreen.speed = pCurrent->fSpeed_;
						stScreen.scale = pCurrent->fScale_;
						stScreen.center = { pCurrent->afCenter_[0], pCurrent->afCenter_[1], pCurrent->afCenter_[2] };
						stScreen.uvCenter = { pCurrent->afUvCenter_[0], pCurrent->afUvCenter_[1] };
					}
					stRender.SetMaterialScreen(sName, stScreen);
				}
			}
		}
	}
}
