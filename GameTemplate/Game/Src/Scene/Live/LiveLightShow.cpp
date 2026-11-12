#include "stdafx.h"
#include "LiveLightShow.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace
{
	const float fTwoPi_ = 6.28318530f;				//! 1周(ラジアン)。
	const float fBeatsPerBar_ = 4.0f;				//! 1小節の拍の数。
	const float fMinHalfWidth_ = 14.0f;				//! 並びが狭いとき(1人など)でも、照明を置く横幅の半分の最小。
	const float fMinDepth_ = 16.0f;					//! 並びが浅いときでも、照明を置く奥行きの最小。

	/* 動き。度で持ち、動きの大きさ(swing)を掛けて使う。*/
	const float fPanDegree_ = 38.0f;				//! 左右に振る大きさ。
	const float fTiltDegree_ = 16.0f;				//! 上下に振る大きさ。

	/* 明るさ。*/
	const float fBeamBrightness_ = 0.4f;			//! ビームの明るさの基準(シェーダーで縁ほど薄くなる)。
	const float fStrobeOnRate_ = 0.12f;				//! ストロボで光っている、半拍の中の割合。
	const float fStrobeIntensity_ = 1.8f;			//! ストロボが光ったときの明るさ。
	const float fChaseLeadIntensity_ = 1.5f;		//! 追いかけで先頭の灯体の明るさ。
	const float fChaseTailIntensity_ = 0.35f;		//! 追いかけで先頭の1つ後ろの明るさ。
	const float fChaseRestIntensity_ = 0.05f;		//! 追いかけでそれ以外の明るさ。
	const float fBeatFlashBase_ = 0.55f;			//! 拍で明滅させるときの、いちばん暗いときの明るさ。
	const float fBeatFlashPeak_ = 0.75f;			//! 拍で明滅させるときに、拍の頭で足す明るさ。
	const float fBeatFlashDecay_ = 7.0f;			//! 拍の頭から暗くなる速さ。

	/* 客席。*/
	const unsigned int uAudienceSeed_ = 20261112u;	//! ペンライトの並びを毎回同じにするための種。
	const float fAudienceWidthRate_ = 1.7f;			//! 客席の横幅(並びの横幅に対する倍率)。
	const float fAudienceGap_ = 4.0f;				//! 床の前の縁から客席までの距離。
	const float fAudienceDepthRate_ = 0.5f;			//! 客席の奥行き(床の前の縁からカメラまでの距離に対する割合)。
	const float fAudienceIntensity_ = 1.6f;			//! ペンライトの明るさ。

	/* 踊り手に当てる光(シーンのスポットライトの番号と、置き方)。*/
	const int iKeyFrontSlot_ = 0;					//! 正面から顔を見せる光。
	const int iKeyLeftSlot_ = 1;					//! 左から当てる色の光。
	const int iKeyRightSlot_ = 2;					//! 右から当てる色の光。
	const int iKeyBackSlot_ = 3;					//! 後ろの上から輪郭を光らせる色の光。
	const float fKeyFrontRate_ = 0.55f;				//! 正面の光の明るさ(色の光に対する割合)。
	const float fKeyBlackoutRate_ = 0.15f;			//! 暗転中に残す正面の光の明るさ。
	const float fKeyRangeRate_ = 3.0f;				//! スポットライトの届く距離(光から並びの中心までの距離に対する倍率)。遠くの光も弱まりすぎないように。
	const float fKeyMinAngle_ = 0.7f;				//! スポットライトの広がりの最小(ラジアン)。
	const float fKeyAngleMargin_ = 1.3f;			//! 並びの端まで入るよう、広がりに足す余裕(倍率)。
	const Vector3 vKeyFrontColor_ = { 0.9f, 0.92f, 1.0f };	//! 正面の光の色。

	/* LED ウォールの色は、今の色の並びをこの割合で使う。*/
	const float fWallColorRate_ = 0.8f;				//! LED ウォールに使う色の濃さ。

	/**
	 * @brief 自動の演出の1区切り。
	 */
	struct AutoCue
	{
		nsApp::nsData::EnLightPattern enPattern;	//! 動き方。
		const char* pColors;						//! 色。
		float fSpeed;								//! 速さ。
		float fIntensity;							//! 明るさ。
		bool bBeatFlash;							//! 拍で明滅させるか。
		bool bColorChase;							//! 拍で色を送るか。
	};

	/*
	 * 自動の演出。1つめは曲の頭だけ(静かに始める)、2つめから先を8小節ごとに繰り返す。
	 * 最後の1つは盛り上がり(速く・明滅・色送り)。
	 */
	const AutoCue aAutoCue_[] =
	{
		{ nsApp::nsData::EnLightPattern::Still,  "#ffffff #ffd9a0",         1.0f, 0.6f, false, false },
		{ nsApp::nsData::EnLightPattern::Sweep,  "#4fc3ff #ffffff",         0.5f, 1.0f, false, false },
		{ nsApp::nsData::EnLightPattern::Fan,    "#ff4fa0 #9c6bff",         0.5f, 1.0f, true,  false },
		{ nsApp::nsData::EnLightPattern::Wave,   "#4fc3ff #9c6bff #ff4fa0", 1.0f, 1.0f, false, true  },
		{ nsApp::nsData::EnLightPattern::Cross,  "#ffe14f #ff4fa0",         1.0f, 1.0f, true,  false },
		{ nsApp::nsData::EnLightPattern::Circle, "#9c6bff #4fc3ff",         0.5f, 1.0f, false, false },
		{ nsApp::nsData::EnLightPattern::Chase,  "#ffffff #4fc3ff",         1.0f, 1.0f, false, false },
		{ nsApp::nsData::EnLightPattern::Sweep,  "#ff4fa0 #ffe14f #4fc3ff", 2.0f, 1.0f, true,  true  },
	};
	const float fAutoCueBars_ = 8.0f;				//! 自動の演出を切り替える小節の数。
	const float fAutoCueFade_ = 1.5f;				//! 自動の演出の切り替えにかける秒数。
	const float fAutoCueMinSecond_ = 180.0f;		//! ライブの長さが分からないときに組んでおく長さ(秒)。

	/**
	 * @brief 小数部分(0〜1)。
	 */
	float Fraction(float fValue)
	{
		return fValue - floorf(fValue);
	}

	/**
	 * @brief 向きを、世界の上の軸まわり(左右)と、横の軸まわり(上下)に回す。
	 * @param vDirection 回す向き。
	 * @param fPanRadian 左右に回す角度。
	 * @param fTiltRadian 上下に回す角度。
	 * @return 回した向き。
	 */
	Vector3 RotateDirection(const Vector3& vDirection, float fPanRadian, float fTiltRadian)
	{
		using namespace DirectX;
		XMVECTOR v = XMVectorSet(vDirection.x, vDirection.y, vDirection.z, 0.0f);

		/* 上下は、向きと世界の上に直交する横の軸まわりに回す。真上・真下を向いているときは回さない。*/
		const XMVECTOR vSide = XMVector3Cross(XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f), v);
		if (XMVectorGetX(XMVector3LengthSq(vSide)) > 1.0e-6f)
			v = XMVector3Rotate(v, XMQuaternionRotationAxis(XMVector3Normalize(vSide), fTiltRadian));

		v = XMVector3Rotate(v, XMQuaternionRotationAxis(XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f), fPanRadian));
		v = XMVector3Normalize(v);
		return Vector3(XMVectorGetX(v), XMVectorGetY(v), XMVectorGetZ(v));
	}

	/**
	 * @brief 色の並びから i 番目の色を取り出す(足りなければ頭へ戻る。空なら白)。
	 */
	Vector3 PickColor(const std::vector<float>& vecColors, int iIndex)
	{
		const int iCount = static_cast<int>(vecColors.size() / 3);
		if (iCount <= 0)
			return Vector3(1.0f, 1.0f, 1.0f);

		const int i = ((iIndex % iCount) + iCount) % iCount;
		return Vector3(vecColors[i * 3 + 0], vecColors[i * 3 + 1], vecColors[i * 3 + 2]);
	}

	/**
	 * @brief きっかけが、灯体のまとまりに効くか。groups が空なら全部に効く。名前の頭が一致すれば効く("side" は "sideL" にも効く)。
	 */
	bool IsCueForRig(const nsApp::nsData::LiveLightCue& stCue, const std::string& sRigName)
	{
		if (stCue.vecGroups_.empty())
			return true;

		for (const std::string& sGroup : stCue.vecGroups_)
		{
			if (sRigName.compare(0, sGroup.size(), sGroup) == 0)
				return true;
		}

		return false;
	}
}


namespace nsApp
{
	namespace nsScene
	{
		LiveLightShow::~LiveLightShow()
		{
			/* ゲームを終えるときは描画エンジンがもう無いので触らない。*/
			if (g_renderingEngine == nullptr)
				return;

			/* 描画エンジンに残さない。*/
			if (bIsStageRegistered_)
				g_renderingEngine->SetStageLightObject(nullptr);
			if (bIsPenlightRegistered_)
				g_renderingEngine->SetPenlightObject(nullptr);

			/* シーンの光を来たときの状態へ戻す(ほかのシーンも同じ光を使うため)。*/
			if (bIsLightSaved_)
				g_renderingEngine->GetLight() = stSavedLight_;
		}


		void LiveLightShow::Begin(const nsData::LiveLightStatus& stStatus, const Vector3& vStageMin, const Vector3& vStageMax, float fLiveSecond)
		{
			if (bIsBegun_)
				return;

			stStatus_ = stStatus;

			/* 踊り手の並び。狭すぎると照明が詰まって見えるので、最小の広さを決めておく。*/
			fCenterX_ = (vStageMin.x + vStageMax.x) * 0.5f;
			fHalfWidth_ = (std::max)(fMinHalfWidth_, (vStageMax.x - vStageMin.x) * 0.5f);
			fFrontZ_ = vStageMin.z;
			fDepth_ = (std::max)(fMinDepth_, vStageMax.z - vStageMin.z);
			fStageHeight_ = vStageMax.y;

			/* シーンの光を控えてから、ライブ用に暗くする(照明の色を目立たせる)。*/
			stSavedLight_ = g_renderingEngine->GetLight();
			bIsLightSaved_ = true;
			const float fAmbient = stStatus_.fAmbient_;
			Vector3 vLightDirection(0.0f, -1.0f, 1.0f);
			vLightDirection.Normalize();
			g_renderingEngine->SetDirectionalLight(vLightDirection, Vector3(fAmbient, fAmbient, fAmbient));
			g_renderingEngine->SetAmbientLight(Vector3(fAmbient, fAmbient, fAmbient * 1.2f));
			g_renderingEngine->SetHemLight(Vector3::Zero, Vector3(fAmbient * 0.3f, fAmbient * 0.3f, fAmbient * 0.6f), Vector3::AxisY);
			for (int i = 0; i < 10; i++)
				g_renderingEngine->SetPointLight(i, Vector3::Zero, Vector3::Zero, 0.0f);

			/* ステージ・灯体・客席を組み立てる。きっかけが無ければ自動の演出を組む。*/
			BuildStage();
			BuildFixtures();
			if (stStatus_.vecCues_.empty())
				BuildAutoCues(fLiveSecond);

			RenderTarget& stMainRenderTarget = g_renderingEngine->GetMainRenderTarget();
			if (stStageRender_.Init(static_cast<int>((std::max)(static_cast<size_t>(1), vecFixtures_.size())), stMainRenderTarget.GetColorBufferFormat(), stMainRenderTarget.GetDepthBufferFormat()))
			{
				g_renderingEngine->SetStageLightObject(&stStageRender_);
				bIsStageRegistered_ = true;
			}
			BuildAudience();

			bIsBegun_ = true;
			Update(0.0f, 0.0f);
		}


		void LiveLightShow::Update(float fSecond, float fDeltaTime)
		{
			if (!bIsBegun_)
				return;

			/* 拍。曲の頭の無音などは beatOffset で合わせる。*/
			const float fBeat = (std::max)(0.0f, fSecond - stStatus_.fBeatOffset_) * stStatus_.fBpm_ / 60.0f;

			/* 灯体ごとに、今と1つ前のきっかけの見え方を求め、切り替えの途中なら混ぜる。*/
			vecBeams_.resize(vecFixtures_.size());
			for (size_t i = 0; i < vecFixtures_.size(); i++)
			{
				const Fixture& stFixture = vecFixtures_[i];
				const nsData::LiveLightRig& stRig = stStatus_.vecRigs_[stFixture.iRig_];
				const nsData::LiveLightCue* pPrev = nullptr;
				const nsData::LiveLightCue* pCue = FindCue(stFixture.iRig_, fSecond, pPrev);

				FixtureLook stLook;
				stLook.vDirection_ = stFixture.vBaseDirection_;
				if (pCue != nullptr)
				{
					stLook = EvaluateCue(stFixture, *pCue, fBeat);
					const float fBlend = (pCue->fFade_ > 0.0f) ? (std::min)(1.0f, (fSecond - pCue->fTime_) / pCue->fFade_) : 1.0f;
					if (pPrev != nullptr && fBlend < 1.0f)
					{
						const FixtureLook stPrevLook = EvaluateCue(stFixture, *pPrev, fBeat);
						stLook.vDirection_.Lerp(fBlend, stPrevLook.vDirection_, stLook.vDirection_);
						stLook.vDirection_.Normalize();
						stLook.vColor_.Lerp(fBlend, stPrevLook.vColor_, stLook.vColor_);
						stLook.fIntensity_ = stPrevLook.fIntensity_ + (stLook.fIntensity_ - stPrevLook.fIntensity_) * fBlend;
					}
				}

				StageLightRender::Beam& stBeam = vecBeams_[i];
				stBeam.origin = { stFixture.vOrigin_.x, stFixture.vOrigin_.y, stFixture.vOrigin_.z };
				stBeam.direction = { stLook.vDirection_.x, stLook.vDirection_.y, stLook.vDirection_.z };
				stBeam.length = stRig.fLength_;
				stBeam.tanHalfAngle = tanf(Math::DegToRad(stRig.fBeamAngle_ * 0.5f));
				stBeam.color = { stLook.vColor_.x, stLook.vColor_.y, stLook.vColor_.z, stLook.fIntensity_ * fBeamBrightness_ };
				stBeam.params = { stRig.fWidth_, stRig.fHeadSize_, 1.0f, 0.0f };
			}

			stStageRender_.SetBeams(vecBeams_);
			stStageRender_.SetTime(fSecond);

			/* 踊り手に当てる光と LED ウォールは、いちばん目立つまとまり(1つめ)の今のきっかけに合わせる。*/
			const nsData::LiveLightCue* pPrev = nullptr;
			UpdateKeyLights(stStatus_.vecRigs_.empty() ? nullptr : FindCue(0, fSecond, pPrev), fBeat);

			/* ペンライトを揺らす。*/
			if (bIsPenlightRegistered_)
				stPenlightRender_.Update(fDeltaTime);
		}


		void LiveLightShow::BuildStage()
		{
			StageLightRender::Settings& stSettings = stStageRender_.GetSettings();
			const nsData::LiveLightStatus& s = stStatus_;

			/* 背景と床の色。*/
			stSettings.backdropTop = { s.afBackdropTop_[0], s.afBackdropTop_[1], s.afBackdropTop_[2], 1.0f };
			stSettings.backdropBottom = { s.afBackdropBottom_[0], s.afBackdropBottom_[1], s.afBackdropBottom_[2], 1.0f };
			stSettings.floorColor = { s.afFloorColor_[0], s.afFloorColor_[1], s.afFloorColor_[2], 1.0f };
			stSettings.edgeColor = { s.afEdgeColor_[0], s.afEdgeColor_[1], s.afEdgeColor_[2], s.afEdgeColor_[3] };
			stSettings.hazeDensity = s.fHaze_;
			stSettings.poolIntensity = s.fPoolIntensity_;

			/* 床は並びの横と後ろへ広げ、前は前の列から少し出した所を縁にする。*/
			const float fFloorX0 = fCenterX_ - fHalfWidth_ - s.fFloorMargin_;
			const float fFloorX1 = fCenterX_ + fHalfWidth_ + s.fFloorMargin_;
			const float fFloorZ0 = fFrontZ_ - s.fFrontMargin_;
			const float fFloorZ1 = fFrontZ_ + fDepth_ + s.fFloorMargin_;
			stSettings.floorRect = { fFloorX0, fFloorZ0, fFloorX1, fFloorZ1 };
			stSettings.floorY = 0.0f;

			/* LED ウォールは床の奥の端に立てる。*/
			stSettings.drawWall = s.bIsWallEnabled_;
			stSettings.wallZ = fFloorZ1;
			stSettings.wallRect = { fFloorX0, 1.0f, fFloorX1, (std::max)(2.0f, s.fWallHeight_) };
			stSettings.wallIntensity = s.fWallIntensity_;
			stSettings.wallSpeed = s.fWallSpeed_;
			stSettings.wallCellSize = s.fWallCellSize_;
		}


		void LiveLightShow::BuildFixtures()
		{
			/* まとまりごとに、1台目から最後まで等間隔に並べ、照らす所へ向ける。*/
			vecFixtures_.clear();
			for (int iRig = 0; iRig < static_cast<int>(stStatus_.vecRigs_.size()); iRig++)
			{
				const nsData::LiveLightRig& stRig = stStatus_.vecRigs_[iRig];
				const Vector3 vFrom = ToWorld(stRig.afFrom_);
				const Vector3 vTo = ToWorld(stRig.afTo_);
				const Vector3 vAim = ToWorld(stRig.afAim_);
				for (int i = 0; i < stRig.iCount_; i++)
				{
					Fixture stFixture;
					stFixture.iRig_ = iRig;
					stFixture.iIndex_ = i;
					stFixture.iCount_ = stRig.iCount_;
					const float fRate = (stRig.iCount_ > 1) ? static_cast<float>(i) / static_cast<float>(stRig.iCount_ - 1) : 0.5f;
					stFixture.vOrigin_.Lerp(fRate, vFrom, vTo);

					/* 照らす所は、灯体の横の位置に合わせて散らす(全員が1点に集まらないように)。*/
					Vector3 vTarget = vAim;
					vTarget.x += (stFixture.vOrigin_.x - vAim.x) * stRig.fAimSpread_;
					Vector3 vDirection = vTarget - stFixture.vOrigin_;
					if (vDirection.LengthSq() < 1.0e-6f)
						vDirection = Vector3(0.0f, -1.0f, 0.0f);
					vDirection.Normalize();
					stFixture.vBaseDirection_ = vDirection;
					vecFixtures_.push_back(stFixture);
				}
			}
		}


		void LiveLightShow::BuildAudience()
		{
			/* 本数や色が無ければ出さない。*/
			if (stStatus_.iAudienceCount_ <= 0 || stStatus_.vecAudienceColors_.size() < 3)
				return;

			/*
			 * 客席は床の前の縁より手前、ステージより低い所。カメラの手前までは広げない(画面を塞ぐため)。
			 * 並びは毎回同じになるよう、決まった種で散らす。
			 */
			const float fEdgeZ = fFrontZ_ - stStatus_.fFrontMargin_;
			const float fCameraZ = g_camera3D->GetPosition().z;
			const float fAudienceDepth = (std::max)(4.0f, (fEdgeZ - fAudienceGap_ - fCameraZ) * fAudienceDepthRate_);
			const float fHalfWidth = (fHalfWidth_ + stStatus_.fFloorMargin_) * fAudienceWidthRate_;
			std::mt19937 stRandom(uAudienceSeed_);
			std::uniform_real_distribution<float> stUnit(0.0f, 1.0f);
			const int iColorCount = static_cast<int>(stStatus_.vecAudienceColors_.size() / 3);

			std::vector<PenlightRender::Instance> vecInstance;
			vecInstance.reserve(stStatus_.iAudienceCount_);
			for (int i = 0; i < stStatus_.iAudienceCount_; i++)
			{
				PenlightRender::Instance stInstance;
				stInstance.position = { fCenterX_ + (stUnit(stRandom) * 2.0f - 1.0f) * fHalfWidth, stStatus_.fAudienceY_, fEdgeZ - fAudienceGap_ - stUnit(stRandom) * fAudienceDepth };
				stInstance.phase = stUnit(stRandom) * fTwoPi_;
				const Vector3 vColor = PickColor(stStatus_.vecAudienceColors_, static_cast<int>(stUnit(stRandom) * iColorCount));
				stInstance.color = { vColor.x, vColor.y, vColor.z, fAudienceIntensity_ };
				vecInstance.push_back(stInstance);
			}

			RenderTarget& stMainRenderTarget = g_renderingEngine->GetMainRenderTarget();
			if (!stPenlightRender_.Init(vecInstance, stMainRenderTarget.GetColorBufferFormat(), stMainRenderTarget.GetDepthBufferFormat()))
				return;

			g_renderingEngine->SetPenlightObject(&stPenlightRender_);
			bIsPenlightRegistered_ = true;
		}


		void LiveLightShow::BuildAutoCues(float fLiveSecond)
		{
			/* 8小節ごとに区切り、1つめは曲の頭だけ、2つめから先を繰り返す。*/
			const float fSegmentSecond = fAutoCueBars_ * fBeatsPerBar_ * 60.0f / stStatus_.fBpm_;
			const float fEndSecond = (fLiveSecond > 0.0f) ? fLiveSecond : fAutoCueMinSecond_;
			const int iCueKind = static_cast<int>(sizeof(aAutoCue_) / sizeof(aAutoCue_[0]));
			int iIndex = 0;
			for (float fTime = 0.0f; fTime < fEndSecond; fTime += fSegmentSecond)
			{
				const AutoCue& stAuto = aAutoCue_[iIndex];
				nsData::LiveLightCue stCue;
				stCue.fTime_ = stStatus_.fBeatOffset_ + fTime;
				stCue.enPattern_ = stAuto.enPattern;
				stCue.vecColors_ = nsData::LiveLightTable::ParseColors(stAuto.pColors);
				stCue.fSpeed_ = stAuto.fSpeed;
				stCue.fIntensity_ = stAuto.fIntensity;
				stCue.fFade_ = fAutoCueFade_;
				stCue.bBeatFlash_ = stAuto.bBeatFlash;
				stCue.bColorChase_ = stAuto.bColorChase;
				stStatus_.vecCues_.push_back(stCue);

				iIndex = (iIndex + 1 < iCueKind) ? iIndex + 1 : 1;
			}
		}


		const nsData::LiveLightCue* LiveLightShow::FindCue(int iRig, float fSecond, const nsData::LiveLightCue*& pOutPrev) const
		{
			/* 時刻の順に並んでいるので、前から見て、始まっているもののうち最後のものが今のきっかけ。*/
			pOutPrev = nullptr;
			const nsData::LiveLightCue* pCurrent = nullptr;
			const std::string& sRigName = stStatus_.vecRigs_[iRig].sName_;
			for (const nsData::LiveLightCue& stCue : stStatus_.vecCues_)
			{
				if (stCue.fTime_ > fSecond)
					break;

				if (!IsCueForRig(stCue, sRigName))
					continue;

				pOutPrev = pCurrent;
				pCurrent = &stCue;
			}

			return pCurrent;
		}


		LiveLightShow::FixtureLook LiveLightShow::EvaluateCue(const Fixture& stFixture, const nsData::LiveLightCue& stCue, float fBeat) const
		{
			const nsData::LiveLightRig& stRig = stStatus_.vecRigs_[stFixture.iRig_];
			const int iCount = (std::max)(1, stFixture.iCount_);
			const int iIndex = stFixture.iIndex_;
			const float fSide = (iCount > 1) ? (static_cast<float>(iIndex) / static_cast<float>(iCount - 1)) * 2.0f - 1.0f : 0.0f;
			const float fOrder = static_cast<float>(iIndex) / static_cast<float>(iCount);
			const float fCycle = fBeat / fBeatsPerBar_ * stCue.fSpeed_;
			const float fPan = Math::DegToRad(fPanDegree_ * stRig.fSwing_);
			const float fTilt = Math::DegToRad(fTiltDegree_ * stRig.fSwing_);

			/* 向き。決めた向きから、動き方に合わせて左右(pan)と上下(tilt)に振る。*/
			float fPanAngle = 0.0f;
			float fTiltAngle = 0.0f;
			switch (stCue.enPattern_)
			{
			case nsData::EnLightPattern::Sweep:
				fPanAngle = fPan * sinf(fTwoPi_ * fCycle);
				break;

			case nsData::EnLightPattern::Fan:
				fPanAngle = fPan * fSide * (0.5f - 0.5f * cosf(fTwoPi_ * fCycle));
				fTiltAngle = fTilt * 0.3f * sinf(fTwoPi_ * fCycle);
				break;

			case nsData::EnLightPattern::Cross:
				fPanAngle = fPan * sinf(fTwoPi_ * fCycle) * ((iIndex % 2 == 0) ? 1.0f : -1.0f);
				break;

			case nsData::EnLightPattern::Wave:
				fPanAngle = fPan * sinf(fTwoPi_ * (fCycle - fOrder));
				fTiltAngle = fTilt * 0.5f * sinf(fTwoPi_ * (fCycle - fOrder) * 2.0f);
				break;

			case nsData::EnLightPattern::Circle:
				fPanAngle = fPan * 0.7f * sinf(fTwoPi_ * (fCycle + fOrder));
				fTiltAngle = fTilt * cosf(fTwoPi_ * (fCycle + fOrder));
				break;

			default:
				/* 止める・ストロボ・追いかけ・暗転は、決めた向きのまま。*/
				break;
			}

			FixtureLook stLook;
			stLook.vDirection_ = RotateDirection(stFixture.vBaseDirection_, fPanAngle, fTiltAngle);

			/* 色。拍ごとに色を送るときは、拍の数だけ隣へずらす。*/
			const int iColorShift = stCue.bColorChase_ ? static_cast<int>(fBeat) : 0;
			stLook.vColor_ = PickColor(stCue.vecColors_, iIndex + iColorShift);

			/* 明るさ。*/
			float fIntensity = stCue.fIntensity_ * stRig.fIntensity_;
			switch (stCue.enPattern_)
			{
			case nsData::EnLightPattern::Blackout:
				fIntensity = 0.0f;
				break;

			case nsData::EnLightPattern::Strobe:
				/* 半拍ごとに、頭の短い間だけ強く光る。*/
				fIntensity *= (Fraction(fBeat * 2.0f) < fStrobeOnRate_) ? fStrobeIntensity_ : 0.0f;
				break;

			case nsData::EnLightPattern::Chase:
			{
				/* 拍ごとに先頭が隣へ移り、すぐ後ろが少し残る。*/
				const int iLead = static_cast<int>(fBeat) % iCount;
				const int iBehind = (iLead - iIndex + iCount) % iCount;
				fIntensity *= (iBehind == 0) ? fChaseLeadIntensity_ : ((iBehind == 1) ? fChaseTailIntensity_ : fChaseRestIntensity_);
				break;
			}

			default:
				break;
			}

			/* 拍の頭でパッと明るくし、次の拍までに落とす。*/
			if (stCue.bBeatFlash_)
				fIntensity *= fBeatFlashBase_ + fBeatFlashPeak_ * expf(-Fraction(fBeat) * fBeatFlashDecay_);

			stLook.fIntensity_ = fIntensity;
			return stLook;
		}


		void LiveLightShow::UpdateKeyLights(const nsData::LiveLightCue* pCue, float fBeat)
		{
			/* 今の色の並びと明るさ。きっかけがまだ無ければ白で静かに照らす。*/
			static const std::vector<float> vecWhite = { 1.0f, 1.0f, 1.0f };
			const std::vector<float>& vecColors = (pCue != nullptr && !pCue->vecColors_.empty()) ? pCue->vecColors_ : vecWhite;
			float fIntensity = (pCue != nullptr) ? pCue->fIntensity_ : 0.6f;
			const bool bIsBlackout = (pCue != nullptr) && pCue->enPattern_ == nsData::EnLightPattern::Blackout;
			if (pCue != nullptr && pCue->bBeatFlash_)
				fIntensity *= fBeatFlashBase_ + fBeatFlashPeak_ * expf(-Fraction(fBeat) * fBeatFlashDecay_);

			/* LED ウォールは今の色の並びの1つめと2つめ。*/
			StageLightRender::Settings& stSettings = stStageRender_.GetSettings();
			const Vector3 vWallA = PickColor(vecColors, 0) * fWallColorRate_;
			const Vector3 vWallB = PickColor(vecColors, 1) * fWallColorRate_;
			stSettings.wallColorA = { vWallA.x, vWallA.y, vWallA.z, 1.0f };
			stSettings.wallColorB = { vWallB.x, vWallB.y, vWallB.z, 1.0f };
			stSettings.wallIntensity = bIsBlackout ? 0.0f : stStatus_.fWallIntensity_ * (std::min)(1.0f, fIntensity);

			if (!stStatus_.bIsKeyLightEnabled_)
				return;

			/* 踊り手の真ん中あたり。*/
			const float fKey = stStatus_.fKeyIntensity_;
			const Vector3 vCenter(fCenterX_, fStageHeight_ * 0.4f, fFrontZ_ + fDepth_ * 0.35f);

			/*
			 * 光の置き場所から並びの中心へ向け、並びの端まで入る広がりと、遠くても弱まりすぎない届く距離にする。
			 * 人数が多いと並びが広く、光も遠くなるので、固定の値だと端の人が暗くなる。
			 */
			const float fHalfWidth = fHalfWidth_;
			auto SetKeyLight = [&vCenter, fHalfWidth](int iSlot, const Vector3& vPosition, const Vector3& vColor)
				{
					const Vector3 vToCenter = vCenter - vPosition;
					const float fDistance = (std::max)(1.0f, vToCenter.Length());
					const float fAngle = (std::max)(fKeyMinAngle_, atanf(fHalfWidth / fDistance) * fKeyAngleMargin_);
					g_renderingEngine->SetSpotLight(iSlot, vPosition, vColor, fDistance * fKeyRangeRate_, vToCenter, fAngle);
				};

			/* 正面: 顔が見えるよう、白い光をいつも少し当てておく(暗転中は弱める)。*/
			const Vector3 vFrontPosition(fCenterX_, fStageHeight_ * 1.6f, fFrontZ_ - fDepth_ - 30.0f);
			const float fFront = fKey * fKeyFrontRate_ * (bIsBlackout ? fKeyBlackoutRate_ : 1.0f);
			SetKeyLight(iKeyFrontSlot_, vFrontPosition, vKeyFrontColor_ * fFront);

			/* 左右と後ろ: 今の色で当てる。暗転中は消す。*/
			const float fColor = bIsBlackout ? 0.0f : fKey * fIntensity;
			const Vector3 vLeftPosition(fCenterX_ - fHalfWidth_ - 30.0f, fStageHeight_ * 1.2f, fFrontZ_ + fDepth_ * 0.3f);
			const Vector3 vRightPosition(fCenterX_ + fHalfWidth_ + 30.0f, fStageHeight_ * 1.2f, fFrontZ_ + fDepth_ * 0.3f);
			const Vector3 vBackPosition(fCenterX_, fStageHeight_ * 2.2f, fFrontZ_ + fDepth_ + 20.0f);
			SetKeyLight(iKeyLeftSlot_, vLeftPosition, PickColor(vecColors, 0) * fColor);
			SetKeyLight(iKeyRightSlot_, vRightPosition, PickColor(vecColors, 1) * fColor);
			SetKeyLight(iKeyBackSlot_, vBackPosition, PickColor(vecColors, 2) * fColor);
		}


		Vector3 LiveLightShow::ToWorld(const float afRelative[3]) const
		{
			/* x は横幅の半分を1、z は前の列を0・後ろの列を1 とした割合。y はそのまま高さ。*/
			return Vector3(fCenterX_ + afRelative[0] * fHalfWidth_, afRelative[1], fFrontZ_ + afRelative[2] * fDepth_);
		}
	}
}
