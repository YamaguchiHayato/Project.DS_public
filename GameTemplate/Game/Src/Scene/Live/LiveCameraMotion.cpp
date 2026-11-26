#include "stdafx.h"
#include "LiveCameraMotion.h"
#include <algorithm>
#include <cmath>

namespace
{
	const float fCurveScale_ = 127.0f;		//! 補間曲線の値の最大(0〜127 を 0〜1 にする)。
	const int iCurveSolveCount_ = 16;		//! 補間曲線の x から t を探す回数(二分探索)。

	/* 補間曲線の並び(Key::aInterp の1つめの添え字)。*/
	const int iCurveX_ = 0;			//! 注視点の X。
	const int iCurveY_ = 1;			//! 注視点の Y。
	const int iCurveZ_ = 2;			//! 注視点の Z。
	const int iCurveRotate_ = 3;	//! 回転。
	const int iCurveDistance_ = 4;	//! 距離。
	const int iCurveViewAngle_ = 5;	//! 画角。

	/**
	 * @brief 3次ベジェ曲線(始点 0、終点 1)の値。
	 */
	float Bezier(float fT, float fP1, float fP2)
	{
		const float fS = 1.0f - fT;
		return 3.0f * fS * fS * fT * fP1 + 3.0f * fS * fT * fT * fP2 + fT * fT * fT;
	}

	/**
	 * @brief 2つの値を割合で混ぜる。
	 */
	float Lerp(float fA, float fB, float fRate)
	{
		return fA + (fB - fA) * fRate;
	}
}


namespace nsApp
{
	namespace nsScene
	{
		bool LiveCameraMotion::Load(const std::string& sPath, float fFps)
		{
			vecKeys_.clear();
			fFps_ = (fFps > 0.0f) ? fFps : 30.0f;

			VMDLoader stLoader;
			if (!stLoader.Load(sPath))
			{
				DebugPrint("[LiveCameraMotion] カメラのモーションを読めない: %s\n", sPath.c_str());
				return false;
			}

			/* VMDLoader が反転して持っている値(Z と回転の X・Y)を、MMD の値へ戻して持つ。*/
			const auto& vecSource = stLoader.GetCameraAnim().keyframes;
			vecKeys_.reserve(vecSource.size());
			for (const VMDCameraKeyFrame& stSource : vecSource)
			{
				Key stKey;
				stKey.fFrame = stSource.frame;
				stKey.afInterest[0] = stSource.pos.x;
				stKey.afInterest[1] = stSource.pos.y;
				stKey.afInterest[2] = -stSource.pos.z;
				stKey.afRotate[0] = -stSource.rot.x;
				stKey.afRotate[1] = -stSource.rot.y;
				stKey.afRotate[2] = stSource.rot.z;
				stKey.fDistance = stSource.distance;
				stKey.fViewAngleDegree = static_cast<float>(stSource.fov);
				memcpy(stKey.aInterp, stSource.interp, sizeof(stKey.aInterp));
				vecKeys_.push_back(stKey);
			}

			if (vecKeys_.empty())
				DebugPrint("[LiveCameraMotion] カメラのキーが入っていない: %s\n", sPath.c_str());

			return IsValid();
		}


		float LiveCameraMotion::GetEndSecond() const
		{
			return vecKeys_.empty() ? 0.0f : vecKeys_.back().fFrame / fFps_;
		}


		void LiveCameraMotion::AddShift(float fStartSecond, float fEndSecond, const float afOffset[3])
		{
			Shift stShift;
			stShift.fStartSecond = fStartSecond;
			stShift.fEndSecond = fEndSecond;
			for (int i = 0; i < 3; i++)
				stShift.afOffset[i] = afOffset[i];
			vecShifts_.push_back(stShift);
		}


		void LiveCameraMotion::Apply(float fSecond) const
		{
			if (vecKeys_.empty())
				return;

			/* その時刻をはさむ2つのキー。端より外は端のキーのまま。*/
			const float fFrame = (std::max)(0.0f, fSecond) * fFps_;
			const auto itNext = std::upper_bound(vecKeys_.begin(), vecKeys_.end(), fFrame, [](float f, const Key& k) { return f < k.fFrame; });
			const Key& stPrev = (itNext == vecKeys_.begin()) ? *itNext : *(itNext - 1);
			const Key& stNext = (itNext == vecKeys_.end()) ? vecKeys_.back() : *itNext;
			const float fSpan = stNext.fFrame - stPrev.fFrame;
			const float fRate = (fSpan > 0.0f) ? (std::clamp)((fFrame - stPrev.fFrame) / fSpan, 0.0f, 1.0f) : 0.0f;

			/* 補間曲線は、後ろのキーに入っているものを使う(MMD の決まり)。*/
			const auto Mix = [&](float fA, float fB, int iCurve) { return Lerp(fA, fB, EvalCurve(stNext.aInterp[iCurve], fRate)); };
			const Vector3 vInterest(
				Mix(stPrev.afInterest[0], stNext.afInterest[0], iCurveX_),
				Mix(stPrev.afInterest[1], stNext.afInterest[1], iCurveY_),
				Mix(stPrev.afInterest[2], stNext.afInterest[2], iCurveZ_));
			const float fRotateX = Mix(stPrev.afRotate[0], stNext.afRotate[0], iCurveRotate_);
			const float fRotateY = Mix(stPrev.afRotate[1], stNext.afRotate[1], iCurveRotate_);
			const float fRotateZ = Mix(stPrev.afRotate[2], stNext.afRotate[2], iCurveRotate_);
			const float fDistance = Mix(stPrev.fDistance, stNext.fDistance, iCurveDistance_);
			const float fViewAngle = Mix(stPrev.fViewAngleDegree, stNext.fViewAngleDegree, iCurveViewAngle_);

			/*
			 * MMD のカメラ: 注視点から、回転させた「後ろ向き」の方向へ距離ぶん離れた所にカメラを置く。
			 * 回転は 上下(X) → ひねり(Z) → 左右(Y) の順に掛ける。
			 * 回転の符号は、MMD の値をこのエンジンの左手系の回転へ合わせるために反転している。
			 */
			using namespace DirectX;
			const XMMATRIX mRotate = XMMatrixRotationX(-fRotateX) * XMMatrixRotationZ(-fRotateZ) * XMMatrixRotationY(-fRotateY);
			const auto Rotate = [&](float fX, float fY, float fZ)
				{
					XMFLOAT3 stOut;
					XMStoreFloat3(&stOut, XMVector3TransformNormal(XMVectorSet(fX, fY, fZ, 0.0f), mRotate));
					return Vector3(stOut.x, stOut.y, stOut.z);
				};
			const Vector3 vOffset = Rotate(0.0f, 0.0f, -fabsf(fDistance));
			const Vector3 vForward = Rotate(0.0f, 0.0f, 1.0f);
			const Vector3 vUp = Rotate(0.0f, 1.0f, 0.0f);

			/* ずらす時間に入っていれば、位置と注視点を同じだけ動かす(向きは変えない)。*/
			Vector3 vShift = Vector3::Zero;
			for (const Shift& stShift : vecShifts_)
			{
				if (fSecond >= stShift.fStartSecond && fSecond < stShift.fEndSecond)
					vShift += Vector3(stShift.afOffset[0], stShift.afOffset[1], stShift.afOffset[2]);
			}

			const Vector3 vEye = vInterest + vOffset + vShift;
			g_camera3D->SetPosition(vEye);
			g_camera3D->SetTarget(vEye + vForward);
			g_camera3D->SetUp(vUp);
			g_camera3D->SetViewAngle(Math::DegToRad(fViewAngle));
			g_camera3D->Update();
		}


		float LiveCameraMotion::EvalCurve(const uint8_t aCurve[4], float fRate)
		{
			/* 曲線の x が fRate になる t を二分探索で探し、そのときの y を返す。*/
			const float fX1 = aCurve[0] / fCurveScale_;
			const float fX2 = aCurve[1] / fCurveScale_;
			const float fY1 = aCurve[2] / fCurveScale_;
			const float fY2 = aCurve[3] / fCurveScale_;
			float fLow = 0.0f;
			float fHigh = 1.0f;
			float fT = fRate;
			for (int i = 0; i < iCurveSolveCount_; i++)
			{
				fT = (fLow + fHigh) * 0.5f;
				if (Bezier(fT, fX1, fX2) < fRate)
					fLow = fT;
				else
					fHigh = fT;
			}
			return Bezier(fT, fY1, fY2);
		}
	}
}
