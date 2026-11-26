#include "stdafx.h"
#include "Src/Actor/Character/Player/MVP/PlayerViewModel.h"
#include "Src/Actor/Character/Player/Player.h"

using namespace DirectX;

namespace
{
	/*
	 * クォータニオンの積は XMQuaternionMultiply(A, B) =「A のあとに B を回す」。
	 * Tools/fbx2pmx/gunpose.py は Hamilton 積 q_mul(B, A) で同じものを書いている(順番が逆に見えるので注意)。
	 */

	const float PI = 3.14159265f;				//! 円周率。
	const float IK_REACH_RATE = 0.9999f;		//! 腕を伸ばし切らないための余裕(伸び切ると肘の向きが決まらない)。
	const float IK_MIN_GAP = 1.0e-4f;			//! 上腕と前腕の長さの差より近い目標を、少しだけ離す。
	const float DEGENERATE_EPSILON = 1.0e-10f;	//! 向きが決まらないとみなす長さの2乗。

	/* リロードの左手(PlayerCalc::CalcReloadMotion の区切りに合わせてある)。*/
	const float RELOAD_HAND_TO_MAGAZINE_START = 0.02f;	//! 左手がマガジンへ向かい始める。
	const float RELOAD_HAND_TO_MAGAZINE_END = 0.18f;	//! 左手がマガジンに着く。
	const float RELOAD_HAND_PULL_START = 0.16f;			//! マガジンを下へ抜き始める。
	const float RELOAD_HAND_PULL_END = 0.26f;			//! 抜き切る。
	const float RELOAD_HAND_INSERT_START = 0.30f;		//! 新しいマガジンを持ち上げ始める。
	const float RELOAD_HAND_INSERT_END = 0.44f;			//! 差し込み終わる。
	const float RELOAD_HAND_RETURN_START = 0.62f;		//! 左手がハンドガードへ戻り始める。
	const float RELOAD_HAND_RETURN_END = 0.84f;			//! 戻り終わる。
	const float RELOAD_HAND_PULL_DOWN = 14.0f;			//! マガジンを抜くとき、左手を下へ下ろす距離(銃の空間)。
	const float RELOAD_HAND_PULL_BACK = 4.0f;			//! 同、手前へ引く距離。
	const float RELOAD_PULL_END = 0.28f;				//! 銃を下げ切る(PlayerCalc と同じ)。
	const float RELOAD_INSERT_START = 0.34f;			//! マガジンを挿し込み始める(PlayerCalc と同じ)。
	const float RELOAD_INSERT_END = 0.52f;				//! 挿し込み終わる(PlayerCalc と同じ)。
	const float RELOAD_RAISE_START = 0.58f;				//! 構え直し始める(PlayerCalc と同じ)。
	const float RELOAD_RAISE_END = 0.96f;				//! 構え直し終わる(PlayerCalc と同じ)。
	const float RELOAD_SETTLE_START = 0.90f;			//! 戻りの行き過ぎ(PlayerCalc と同じ)。

	/* 銃の動き(カメラ空間)。今まで画面に浮かせていた銃と同じ動きを、グリップを支点にして付ける。*/
	/*
	 * 走っている間は、銃を体の前で斜めに抱える(銃口を内側へ向けて倒す)。
	 * 銃口を下げるだけだとグリップを支点に銃床が持ち上がり、カメラの前を塞ぐため、内側へ向けて銃床を右へ逃がす。
	 * Tools/fbx2pmx/gunpose.py の SPRINT_LOWER_* と同じ値にしておく。
	 */
	const float SPRINT_LOWER_DEGREE = 10.0f;		//! 走っている間に銃口を下げる角度(度)。
	const float SPRINT_LOWER_YAW_DEGREE = 30.0f;	//! 走っている間に銃口を内側へ向ける角度(度)。
	const float SPRINT_LOWER_ROLL_DEGREE = 35.0f;	//! 走っている間に銃を内側へ倒す角度(度)。
	const float SPRINT_LOWER_DOWN = 6.0f;			//! 走っている間に銃を下げる距離。
	const float SPRINT_LOWER_IN = 2.0f;				//! 走っている間に銃を内側へ寄せる距離。
	const float DEPLOY_LOWER_DEGREE = 50.0f;		//! 持ち替えた直後に銃口を下げている角度(度)。
	const float DEPLOY_LOWER_DOWN = 22.0f;			//! 持ち替えた直後に銃を下げている距離。
	const float DUAL_SWAP_LEFT_DOWN = 45.0f;		//! 二丁持ちになった瞬間の演出で、左の銃を出すまで左手を下げておく距離(画面の外へ逃がす)。
	const float KICK_PITCH_PER_UNIT = 0.7f;			//! 撃ったときの跳ね上がり(キックバック1あたりの角度、度)。
	const float KICK_BACK_RATE = 0.6f;				//! 撃ったときに銃が手前へ下がる量(キックバックに対する割合)。
	const float ADS_KICK_RATE = 0.4f;				//! 覗き込み中の跳ね上がりの割合。
	const float SHOVE_PITCH_DEGREE = 14.0f;			//! 突き飛ばしたときに銃口を上げる角度(度)。

	/**
	 * @brief 両端がなめらかな 0〜1 の補間値。
	 */
	float SmoothStep(float fStart, float fEnd, float fValue)
	{
		if (fEnd <= fStart)
			return (fValue < fStart) ? 0.0f : 1.0f;

		float fRate = (fValue - fStart) / (fEnd - fStart);
		if (fRate < 0.0f)
			fRate = 0.0f;
		if (fRate > 1.0f)
			fRate = 1.0f;

		return fRate * fRate * (3.0f - 2.0f * fRate);
	}

	/**
	 * @brief fStart〜fEnd で 0→1→0 と1往復する値。
	 */
	float PulseCurve(float fStart, float fEnd, float fValue)
	{
		if (fValue <= fStart || fValue >= fEnd || fEnd <= fStart)
			return 0.0f;

		return sinf(PI * (fValue - fStart) / (fEnd - fStart));
	}

	/**
	 * @brief 銃の傾き(度)。pitch は銃口が上、yaw は右、roll は上面が右へ倒れる向きが正。
	 * @details roll → pitch → yaw の順に回す(gunpose.gun_angles と同じ)。
	 */
	XMVECTOR GunAngles(float fPitch, float fYaw, float fRoll)
	{
		const XMVECTOR qRoll = XMQuaternionRotationAxis(XMVectorSet(0.0f, 0.0f, -1.0f, 0.0f), XMConvertToRadians(fRoll));
		const XMVECTOR qPitch = XMQuaternionRotationAxis(XMVectorSet(-1.0f, 0.0f, 0.0f, 0.0f), XMConvertToRadians(fPitch));
		const XMVECTOR qYaw = XMQuaternionRotationAxis(XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f), XMConvertToRadians(fYaw));
		return XMQuaternionNormalize(XMQuaternionMultiply(XMQuaternionMultiply(qRoll, qPitch), qYaw));
	}

	/**
	 * @brief モデル空間(正面 -Z)とカメラ空間(前 +Z)の向きの読み替え(Y 軸まわり 180 度)。
	 */
	XMVECTOR FlipVector(FXMVECTOR v)
	{
		return XMVectorMultiply(v, XMVectorSet(-1.0f, 1.0f, -1.0f, 1.0f));
	}

	/**
	 * @brief Y 軸まわり 180 度の読み替えを回転に施す。
	 */
	XMVECTOR FlipRotation(FXMVECTOR q)
	{
		return XMVectorMultiply(q, XMVectorSet(-1.0f, 1.0f, -1.0f, 1.0f));
	}

	/**
	 * @brief 左右(X)を反転した回転(MMD の反転貼り付けと同じ)。
	 */
	XMVECTOR MirrorRotation(FXMVECTOR q)
	{
		return XMVectorMultiply(q, XMVectorSet(1.0f, -1.0f, -1.0f, 1.0f));
	}

	/**
	 * @brief 向き vFrom を向き vTo へ回す最小の回転。
	 */
	XMVECTOR RotationBetween(FXMVECTOR vFrom, FXMVECTOR vTo)
	{
		const XMVECTOR a = XMVector3Normalize(vFrom);
		const XMVECTOR b = XMVector3Normalize(vTo);
		const float fDot = XMVectorGetX(XMVector3Dot(a, b));
		if (fDot > 1.0f - 1.0e-6f)
			return XMQuaternionIdentity();

		if (fDot < -1.0f + 1.0e-6f)
		{
			/* 真逆なら、直交する軸のどれかで半回転する。*/
			XMVECTOR vAxis = XMVector3Cross(a, XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f));
			if (XMVectorGetX(XMVector3LengthSq(vAxis)) < 1.0e-8f)
				vAxis = XMVector3Cross(a, XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
			return XMQuaternionRotationAxis(XMVector3Normalize(vAxis), PI);
		}

		const XMVECTOR vAxis = XMVector3Cross(a, b);
		return XMQuaternionNormalize(XMVectorSetW(vAxis, 1.0f + fDot));
	}

	/**
	 * @brief q のうち vAxis まわりの回転(ひねり)だけを取り出す。
	 */
	XMVECTOR TwistAbout(FXMVECTOR q, FXMVECTOR vAxis)
	{
		const XMVECTOR vNormal = XMVector3Normalize(vAxis);
		const XMVECTOR vProjected = XMVectorMultiply(vNormal, XMVector3Dot(q, vNormal));
		const XMVECTOR qTwist = XMVectorSetW(vProjected, XMVectorGetW(q));
		if (XMVectorGetX(XMVector4LengthSq(qTwist)) < 1.0e-12f)
			return XMQuaternionIdentity();

		return XMQuaternionNormalize(qTwist);
	}

	/**
	 * @brief vPivot を支点に、位置と向きを qExtra だけ回す。
	 */
	void RotateAbout(XMVECTOR& vPosition, XMVECTOR& qRotation, FXMVECTOR vPivot, FXMVECTOR qExtra)
	{
		vPosition = XMVectorAdd(vPivot, XMVector3Rotate(XMVectorSubtract(vPosition, vPivot), qExtra));
		qRotation = XMQuaternionNormalize(XMQuaternionMultiply(qRotation, qExtra));
	}

	/**
	 * @brief 3つの小数の配列を XMVECTOR にする。
	 */
	XMVECTOR LoadFloat3(const float afValue[3])
	{
		return XMVectorSet(afValue[0], afValue[1], afValue[2], 0.0f);
	}

	/**
	 * @brief Vector3 を XMVECTOR にする。
	 */
	XMVECTOR LoadVector3(const Vector3& v)
	{
		return XMVectorSet(v.x, v.y, v.z, 0.0f);
	}

	/**
	 * @brief 基準姿勢でのボーンの位置を XMVECTOR にする。
	 */
	XMVECTOR LoadRestPosition(const PMXPose& stPose, int iBone)
	{
		const XMFLOAT3 vRest = stPose.GetRestPosition(iBone);
		return XMLoadFloat3(&vRest);
	}

	/**
	 * @brief XMVECTOR を Vector3 にする。
	 */
	Vector3 StoreVector3(FXMVECTOR v)
	{
		return Vector3(XMVectorGetX(v), XMVectorGetY(v), XMVectorGetZ(v));
	}

	/**
	 * @brief 今のカメラ(g_camera3D)の向きを、カメラ空間 → ワールドの回転にする。
	 * @return カメラの向き。
	 */
	Quaternion MakeCameraRotation()
	{
		/* カメラの右・上・前を行に並べた行列から回転を作る。*/
		Vector3 vRight = g_camera3D->GetRight();
		Vector3 vForward = g_camera3D->GetForward();
		Vector3 vUp = Cross(vForward, vRight);
		vRight.Normalize();
		vForward.Normalize();
		vUp.Normalize();
		Matrix mCamera = Matrix::Identity;
		mCamera.m[0][0] = vRight.x;		mCamera.m[0][1] = vRight.y;		mCamera.m[0][2] = vRight.z;
		mCamera.m[1][0] = vUp.x;		mCamera.m[1][1] = vUp.y;		mCamera.m[1][2] = vUp.z;
		mCamera.m[2][0] = vForward.x;	mCamera.m[2][1] = vForward.y;	mCamera.m[2][2] = vForward.z;

		Quaternion qCamera;
		qCamera.SetRotation(mCamera);
		return qCamera;
	}

	/* VPD の指のボーン名(左右の頭に「右」「左」を付けて使う)。*/
	const char* sFingerBoneNameList_[] =
	{
		u8"親指０", u8"親指１", u8"親指２",
		u8"人指１", u8"人指２", u8"人指３",
		u8"中指１", u8"中指２", u8"中指３",
		u8"薬指１", u8"薬指２", u8"薬指３",
		u8"小指１", u8"小指２", u8"小指３",
	};

	/* 手の形を測るのに使う指(付け根の真ん中を、手で握る場所の基準にする)。*/
	const char* sKnuckleBoneNameList_[] = { u8"人指１", u8"中指１", u8"薬指１", u8"小指１" };
	const char* sRightSide_ = u8"右";	//! 右のボーン名の頭。
	const char* sLeftSide_ = u8"左";	//! 左のボーン名の頭。
}


namespace nsApp
{
	namespace nsActor
	{
		PlayerViewModel::~PlayerViewModel()
		{
			/*
			 * ゲームを終えるときは、グラフィックス側が片付いてから各オブジェクトが壊される。
			 * そのときに描画エンジンへ触ると、すでに無いものを触ることになるので何もしない。
			 */
			if (g_renderingEngine == nullptr)
				return;

			/* 描画エンジンに、壊れた腕を残さない。*/
			SetVisible(false);
		}


		bool PlayerViewModel::Init()
		{
			const nsData::ViewModelStatus& stStatus = nsData::ViewModelTable::Get();

			/* 腕のモデルを読む。無ければ今まで通り、銃だけを画面に出す。*/
			stPmxLoader_.LoadFromFile(stStatus.sModelPath_, stPmxModel_);
			if (stPmxModel_.vertices.empty())
			{
				DebugPrintW(L"[PlayerViewModel] 腕のモデルを読み込めなかった: %hs\n", stStatus.sModelPath_.c_str());
				return false;
			}

			/* 姿勢はこちらで作って描画へ渡す。ボーン番号もこの姿勢から引く。*/
			stPose_.Init(stPmxModel_);

			/* 腕のボーンを調べる。腕・ひじ・手首と指が無いモデルでは銃に手を添えられない。*/
			FindArmBones(sRightSide_, astArm_[0]);
			FindArmBones(sLeftSide_, astArm_[1]);
			if (!astArm_[0].bIsValid_ || !astArm_[1].bIsValid_)
			{
				DebugPrintW(L"[PlayerViewModel] 腕のボーン(腕・ひじ・手首・指)が揃っていないので腕は出さない。\n");
				return false;
			}

			/* 描く準備。テクスチャを読み終えるまで進める。*/
			RenderTarget& stMainRenderTarget = g_renderingEngine->GetMainRenderTarget();
			if (!stPmxRender_.Init(stPmxModel_, stMainRenderTarget.GetColorBufferFormat(), stMainRenderTarget.GetDepthBufferFormat()))
			{
				DebugPrintW(L"[PlayerViewModel] 腕の描画の初期化に失敗した。\n");
				return false;
			}
			while (stPmxRender_.UpdateLoader()) {}

			/*
			 * 腕はカメラに貼り付いて動くので、残像(モーションブラー)は付けない。
			 * 揺れもの(髪など)の物理も要らない。縁の白い光は銃(通常のモデル)に無いので消し、
			 * 代わりにシーンの光で照らして、暗いステージでも銃と同じ明るさにする。
			 */
			stPmxRender_.SetMotionBlurEnable(false);
			stPmxRender_.SetPhysicsEnabled(false);
			stPmxRender_.SetRimStrength(0.0f);
			stPmxRender_.SetSceneLighting(true, stStatus.fLightBoost_);

			/* 姿勢はこちらで作って渡す(VMD の代わりに使われる)。*/
			stPmxRender_.SetPose(&stPose_);

			/* 持ち方ごとの VPD を読む。読めなかった持ち方は基準姿勢のまま(IK で手だけは銃へ付く)。*/
			const int iNumHold = static_cast<int>(nsWeapon::EnViewHold::Num);
			for (int i = 0; i < iNumHold; i++)
			{
				const nsData::ViewHoldStatus& stHold = stStatus.aHolds_[i];
				astHipPose_[i].Load(stHold.sPosePath_);
				if (!stHold.sAdsPosePath_.empty() && stHold.sAdsPosePath_ != stHold.sPosePath_)
					astAdsPose_[i].Load(stHold.sAdsPosePath_);
			}

			/* 目(カメラに合わせる点)。目が無いモデルは頭で代わりにする。*/
			aiEye_[0] = stPose_.FindBone(u8"右目");
			aiEye_[1] = stPose_.FindBone(u8"左目");
			iHead_ = stPose_.FindBone(u8"頭");

			/* 倍率は基準姿勢の目の高さを、ゲームの目の高さに合わせて決める(指定があればそれを使う)。*/
			fModelScale_ = stStatus.fScale_;
			if (fModelScale_ <= 0.0f)
			{
				float fEyeY = 0.0f;
				int iEyeCount = 0;
				for (int iEye : aiEye_)
				{
					if (iEye < 0)
						continue;
					fEyeY += stPose_.GetRestPosition(iEye).y;
					iEyeCount++;
				}
				if (iEyeCount == 0 && iHead_ >= 0)
				{
					fEyeY = stPose_.GetRestPosition(iHead_).y;
					iEyeCount = 1;
				}
				const float fRestEyeHeight = (iEyeCount > 0) ? (fEyeY / static_cast<float>(iEyeCount)) : 0.0f;
				fModelScale_ = (fRestEyeHeight > 0.0f && pPlayer_ != nullptr) ? (pPlayer_->GetPlayerStatus().fEyeHeight_ / fRestEyeHeight) : 1.0f;
			}

			/* 二丁持ちで右手の握りを左手へ写すための、左右の指の組。*/
			vecFingerPair_.clear();
			for (const char* pFinger : sFingerBoneNameList_)
			{
				const int iRight = stPose_.FindBone(std::string(sRightSide_) + pFinger);
				const int iLeft = stPose_.FindBone(std::string(sLeftSide_) + pFinger);
				if (iRight >= 0 && iLeft >= 0)
					vecFingerPair_.push_back({ iRight, iLeft });
			}

			bIsLoaded_ = true;
			return true;
		}


		void PlayerViewModel::FindArmBones(const char* pSide, ArmBones& stOutArm)
		{
			const std::string sSide = pSide;
			stOutArm.iUpper_ = stPose_.FindBone(sSide + u8"腕");
			stOutArm.iLower_ = stPose_.FindBone(sSide + u8"ひじ");
			stOutArm.iTwist_ = stPose_.FindBone(sSide + u8"手捩");
			stOutArm.iWrist_ = stPose_.FindBone(sSide + u8"手首");
			const int iIndex1 = stPose_.FindBone(sSide + u8"人指１");
			const int iMiddle1 = stPose_.FindBone(sSide + u8"中指１");
			const int iPinky1 = stPose_.FindBone(sSide + u8"小指１");
			const int iThumb2 = stPose_.FindBone(sSide + u8"親指２");
			stOutArm.bIsValid_ = stOutArm.iUpper_ >= 0 && stOutArm.iLower_ >= 0 && stOutArm.iWrist_ >= 0
				&& iIndex1 >= 0 && iMiddle1 >= 0 && iPinky1 >= 0 && iThumb2 >= 0;
			if (!stOutArm.bIsValid_)
				return;

			/*
			 * 基準姿勢での手の形(restpose.hand_frame と同じ定義)。
			 * K: 人差し指の付け根 → 小指の付け根、F: 手首 → 中指の付け根(K に直交させる)、
			 * N: 手のひらの向き。F×K のうち親指がある側。
			 */
			const XMVECTOR vWrist = LoadRestPosition(stPose_, stOutArm.iWrist_);
			const XMVECTOR vIndex1 = LoadRestPosition(stPose_, iIndex1);
			const XMVECTOR vMiddle1 = LoadRestPosition(stPose_, iMiddle1);
			const XMVECTOR vPinky1 = LoadRestPosition(stPose_, iPinky1);
			const XMVECTOR vThumb2 = LoadRestPosition(stPose_, iThumb2);
			const XMVECTOR vK = XMVector3Normalize(XMVectorSubtract(vPinky1, vIndex1));
			XMVECTOR vF = XMVector3Normalize(XMVectorSubtract(vMiddle1, vWrist));
			vF = XMVector3Normalize(XMVectorSubtract(vF, XMVectorMultiply(vK, XMVector3Dot(vF, vK))));
			XMVECTOR vN = XMVector3Normalize(XMVector3Cross(vF, vK));
			if (XMVectorGetX(XMVector3Dot(XMVectorSubtract(vThumb2, vWrist), vN)) < 0.0f)
				vN = XMVectorNegate(vN);
			XMStoreFloat3(&stOutArm.vPalmNormal_, vN);

			XMVECTOR vKnuckles = XMVectorZero();
			for (const char* pFinger : sKnuckleBoneNameList_)
			{
				const int iBone = stPose_.FindBone(sSide + pFinger);
				if (iBone >= 0)
					vKnuckles = XMVectorAdd(vKnuckles, LoadRestPosition(stPose_, iBone));
			}
			XMStoreFloat3(&stOutArm.vKnuckles_, XMVectorScale(vKnuckles, 1.0f / static_cast<float>(_countof(sKnuckleBoneNameList_))));
			XMStoreFloat3(&stOutArm.vWristRest_, vWrist);

			const XMVECTOR vElbow = LoadRestPosition(stPose_, stOutArm.iLower_);
			XMStoreFloat3(&stOutArm.vForearmAxis_, XMVector3Normalize(XMVectorSubtract(vWrist, vElbow)));
		}


		void PlayerViewModel::SetVisible(bool bIsVisible)
		{
			/* 読み込めていない腕は出さない。*/
			const bool bIsRegister = bIsVisible && bIsLoaded_;

			/* 腕を出さない間は銃口も求められない。出し直したら次の Update で求め直す。*/
			if (!bIsRegister)
				bHasMuzzle_ = false;

			/* すでにその状態なら何もしない(二重に登録・解除しないため)。*/
			if (bIsRegister == bIsRegistered_)
				return;

			if (bIsRegister)
				g_renderingEngine->AddPMXObject(&stPmxRender_);
			else
				g_renderingEngine->RemovePMXObject(&stPmxRender_);

			bIsRegistered_ = bIsRegister;
		}


		void PlayerViewModel::Update(nsWeapon::Weapon* pWeapon)
		{
			if (!bIsLoaded_ || pPlayer_ == nullptr || pWeapon == nullptr)
				return;

			const nsData::ViewModelStatus& stStatus = nsData::ViewModelTable::Get();
			const nsWeapon::WeaponViewHold& stView = pWeapon->GetViewHold();
			const int iHold = static_cast<int>(stView.enHold_);
			const nsData::ViewHoldStatus& stHold = stStatus.aHolds_[iHold];
			const float fAds = pPlayer_->GetAdsRate();

			/* カメラ(シーンがこのフレームに置いたもの)。腕と銃はこれに貼り付ける。*/
			vCameraPosition_ = g_camera3D->GetPosition();
			qCamera_ = MakeCameraRotation();

			/* 1. VPD を当てる(腰だめと覗き込みを混ぜる)。*/
			stPose_.Reset();
			if (astHipPose_[iHold].IsLoaded())
				stPose_.Blend(astHipPose_[iHold], 1.0f);
			if (astAdsPose_[iHold].IsLoaded())
				stPose_.Blend(astAdsPose_[iHold], fAds);
			if (stHold.bIsDual_)
				MirrorRightFingersToLeft();
			stPose_.Update();

			/* VPD を当てた目の位置。腰だめでは腕ごと前へ出し、覗き込みでは VPD どおり頬付けの位置へ戻す。*/
			{
				XMVECTOR vEye = XMVectorZero();
				int iEyeCount = 0;
				for (int iEye : aiEye_)
				{
					if (iEye < 0)
						continue;
					vEye = XMVectorAdd(vEye, XMLoadFloat3(&stPose_.GetGlobalPosition(iEye)));
					iEyeCount++;
				}
				if (iEyeCount > 0)
					vEye = XMVectorScale(vEye, 1.0f / static_cast<float>(iEyeCount));
				else if (iHead_ >= 0)
					vEye = XMLoadFloat3(&stPose_.GetGlobalPosition(iHead_));
				XMStoreFloat3(&vEye_, vEye);
				XMStoreFloat3(&vEyeOffset_, XMVectorLerp(LoadVector3(stHold.vEyeOffset_), LoadVector3(stHold.vAdsEyeOffset_), fAds));
			}

			/* VPD で銃を正面へ構えたときの手首の向き・位置と、肘の向き(IK で書き換える前に控える)。*/
			XMVECTOR aqVpdWrist[2];
			XMVECTOR avVpdWrist[2];
			XMVECTOR avPole[2];
			for (int i = 0; i < 2; i++)
			{
				aqVpdWrist[i] = XMLoadFloat4(&stPose_.GetGlobalRotation(astArm_[i].iWrist_));
				avVpdWrist[i] = XMLoadFloat3(&stPose_.GetGlobalPosition(astArm_[i].iWrist_));
				avPole[i] = CalcPole(astArm_[i]);
			}
			if (stHold.bIsDual_)
			{
				/* 二丁持ちの左手は、右手を左右反転した握りにする。*/
				aqVpdWrist[1] = MirrorRotation(aqVpdWrist[0]);
				avPole[1] = XMVectorMultiply(avPole[0], XMVectorSet(-1.0f, 1.0f, 1.0f, 0.0f));
			}

			/* 2. 銃を置く(カメラ空間)。*/
			XMVECTOR vGunPosition;
			XMVECTOR qGunRotation;
			BuildGunPlacement(stHold, stView, 1.0f, vGunPosition, qGunRotation);
			iGunCount_ = 1;

			/* 銃口はカメラ空間のまま控える。撃つときにその時のカメラでワールドへ直す(GetMuzzlePosition)。*/
			XMStoreFloat3(&avMuzzleCamera_[0], XMVectorAdd(vGunPosition, XMVector3Rotate(LoadFloat3(stView.afMuzzle_), qGunRotation)));

			/* 3. 右手をグリップへ。手首は「VPD の向き」を銃と一緒に回したもの。*/
			{
				const XMVECTOR qHand = XMQuaternionNormalize(XMQuaternionMultiply(aqVpdWrist[0], FlipRotation(qGunRotation)));
				const XMVECTOR vAnchor = ToModel(XMVectorAdd(vGunPosition, XMVector3Rotate(LoadFloat3(stView.afGripRight_), qGunRotation)));
				SolveArm(astArm_[0], CalcWristTarget(astArm_[0], vAnchor, qHand, stHold.fRightGripDepth_), qHand, avPole[0]);
			}

			if (stHold.bIsDual_)
			{
				/* 二丁持ち: 左手は左の銃(右の銃を左右反転して置いたもの)を握る。*/
				XMVECTOR vLeftPosition;
				XMVECTOR qLeftRotation;
				BuildGunPlacement(stHold, stView, -1.0f, vLeftPosition, qLeftRotation);
				const XMVECTOR vGrip = XMVectorSet(-stView.afGripRight_[0], stView.afGripRight_[1], stView.afGripRight_[2], 0.0f);
				const XMVECTOR qHand = XMQuaternionNormalize(XMQuaternionMultiply(aqVpdWrist[1], FlipRotation(qLeftRotation)));
				XMVECTOR vLeftHand = XMVectorAdd(vLeftPosition, XMVector3Rotate(vGrip, qLeftRotation));

				/*
				 * 二丁持ちになった瞬間の演出で、画面が沈みきるまでは左の銃を出さない(PlayerView)。
				 * そのあいだ左手だけが銃を握る形で浮いて見えないよう、画面の下へ下げて外へ逃がしておく。
				 */
				if (pPlayer_->IsDualSwapHidden())
					vLeftHand = XMVectorAdd(vLeftHand, XMVectorSet(0.0f, -DUAL_SWAP_LEFT_DOWN, 0.0f, 0.0f));

				const XMVECTOR vAnchor = ToModel(vLeftHand);
				SolveArm(astArm_[1], CalcWristTarget(astArm_[1], vAnchor, qHand, stHold.fRightGripDepth_), qHand, avPole[1]);

				avGunPosition_[1] = StoreVector3(vLeftPosition);
				aqGunRotation_[1] = Quaternion(XMVectorGetX(qLeftRotation), XMVectorGetY(qLeftRotation), XMVectorGetZ(qLeftRotation), XMVectorGetW(qLeftRotation));
				iGunCount_ = 2;

				/* 左の銃は右の銃を左右反転して置いているので、銃口も左右を反転する。*/
				const XMVECTOR vMuzzle = XMVectorSet(-stView.afMuzzle_[0], stView.afMuzzle_[1], stView.afMuzzle_[2], 0.0f);
				XMStoreFloat3(&avMuzzleCamera_[1], XMVectorAdd(vLeftPosition, XMVector3Rotate(vMuzzle, qLeftRotation)));
			}
			else if (stHold.bIsTwoHanded_)
			{
				/*
				 * 左手: ハンドガード(または VPD の右手との位置関係)。
				 * リロード中はマガジンへ寄せ、抜いて・挿して・戻す。
				 */
				const float fReload = pWeapon->GetReloadRate();
				const float fToMagazine = SmoothStep(RELOAD_HAND_TO_MAGAZINE_START, RELOAD_HAND_TO_MAGAZINE_END, fReload) - SmoothStep(RELOAD_HAND_RETURN_START, RELOAD_HAND_RETURN_END, fReload);
				const float fPull = SmoothStep(RELOAD_HAND_PULL_START, RELOAD_HAND_PULL_END, fReload) - SmoothStep(RELOAD_HAND_INSERT_START, RELOAD_HAND_INSERT_END, fReload);
				const bool bIsPoseHand = stHold.enLeftHand_ == nsData::EnViewLeftHand::Pose;
				const XMVECTOR vMagazine = LoadFloat3(stView.afMagazine_);
				const XMVECTOR vBase = bIsPoseHand ? vMagazine : LoadFloat3(stView.afGripLeft_);
				XMVECTOR vGrip = XMVectorLerp(vBase, vMagazine, fToMagazine);
				vGrip = XMVectorAdd(vGrip, XMVectorSet(0.0f, -RELOAD_HAND_PULL_DOWN * fPull, -RELOAD_HAND_PULL_BACK * fPull, 0.0f));

				XMVECTOR qHand = XMQuaternionNormalize(XMQuaternionMultiply(aqVpdWrist[1], FlipRotation(qGunRotation)));
				const XMVECTOR vAnchor = ToModel(XMVectorAdd(vGunPosition, XMVector3Rotate(vGrip, qGunRotation)));
				XMVECTOR vTarget = CalcWristTarget(astArm_[1], vAnchor, qHand, stHold.fLeftGripDepth_);
				if (bIsPoseHand)
				{
					/* VPD の右手との位置関係のまま(拳銃を両手で包む握り)。リロード中だけ銃の上の場所へ寄せる。*/
					const XMVECTOR qRight = XMLoadFloat4(&stPose_.GetGlobalRotation(astArm_[0].iWrist_));
					const XMVECTOR vRight = XMLoadFloat3(&stPose_.GetGlobalPosition(astArm_[0].iWrist_));
					const XMVECTOR qMoved = XMQuaternionNormalize(XMQuaternionMultiply(XMQuaternionConjugate(aqVpdWrist[0]), qRight));
					const XMVECTOR vPoseTarget = XMVectorAdd(vRight, XMVector3Rotate(XMVectorSubtract(avVpdWrist[1], avVpdWrist[0]), qMoved));
					const XMVECTOR qPoseHand = XMQuaternionNormalize(XMQuaternionMultiply(aqVpdWrist[1], qMoved));
					vTarget = XMVectorLerp(vPoseTarget, vTarget, fToMagazine);
					qHand = XMQuaternionSlerp(qPoseHand, qHand, fToMagazine);
				}
				SolveArm(astArm_[1], vTarget, qHand, avPole[1]);
			}

			/* カメラ空間 → ワールド。*/
			const XMVECTOR qCamera = XMLoadFloat4(&qCamera_.vec);
			const XMVECTOR vCamera = LoadVector3(vCameraPosition_);
			avGunPosition_[0] = StoreVector3(XMVectorAdd(vCamera, XMVector3Rotate(vGunPosition, qCamera)));
			const XMVECTOR qWorld = XMQuaternionNormalize(XMQuaternionMultiply(qGunRotation, qCamera));
			aqGunRotation_[0] = Quaternion(XMVectorGetX(qWorld), XMVectorGetY(qWorld), XMVectorGetZ(qWorld), XMVectorGetW(qWorld));
			if (iGunCount_ == 2)
			{
				const XMVECTOR vLeft = LoadVector3(avGunPosition_[1]);
				const XMVECTOR qLeft = XMLoadFloat4(&aqGunRotation_[1].vec);
				avGunPosition_[1] = StoreVector3(XMVectorAdd(vCamera, XMVector3Rotate(vLeft, qCamera)));
				const XMVECTOR qLeftWorld = XMQuaternionNormalize(XMQuaternionMultiply(qLeft, qCamera));
				aqGunRotation_[1] = Quaternion(XMVectorGetX(qLeftWorld), XMVectorGetY(qLeftWorld), XMVectorGetZ(qLeftWorld), XMVectorGetW(qLeftWorld));
			}

			/* 腕のモデルをカメラに合わせて置く(姿勢は stPose_ を描画エンジンが読む)。*/
			PlaceModel();
			bHasMuzzle_ = true;
		}


		bool PlayerViewModel::GetMuzzlePosition(int iIndex, Vector3& vOutPosition) const
		{
			/* 腕を出していない(三人称・読み込めていない)か、その銃を置いていなければ求められない。*/
			if (!bHasMuzzle_ || iIndex < 0 || iIndex >= iGunCount_)
				return false;

			/*
			 * カメラ空間の銃口を、今のカメラでワールドへ直す。
			 * 撃つ処理は腕の更新より先に走るので、前のフレームのワールド座標を使うと視点を振ったぶんだけ銃口から外れる。
			 * カメラはシーンが先に置いているので、今のカメラで直せばこのフレームに描く銃の銃口に重なる。
			 */
			Vector3 vMuzzle(avMuzzleCamera_[iIndex].x, avMuzzleCamera_[iIndex].y, avMuzzleCamera_[iIndex].z);
			MakeCameraRotation().Apply(vMuzzle);
			vOutPosition = g_camera3D->GetPosition() + vMuzzle;
			return true;
		}


		void PlayerViewModel::BuildGunPlacement(const nsData::ViewHoldStatus& stHold, const nsWeapon::WeaponViewHold& stView, float fSide, XMVECTOR& vOutPosition, XMVECTOR& qOutRotation) const
		{
			const nsData::ViewModelStatus& stStatus = nsData::ViewModelTable::Get();
			const nsData::PlayerStatus& stPlayerStatus = pPlayer_->GetPlayerStatus();
			const nsWeapon::Weapon* pWeapon = pPlayer_->GetWeaponInventory().GetCurrentWeapon();
			const float fAds = pPlayer_->GetAdsRate();

			/* 腰だめ: 右手のグリップを決まった場所へ、少し傾けて置く(二丁持ちの左手ぶんは左右反転)。*/
			const XMVECTOR qHip = GunAngles(stHold.vHipAngle_.x, stHold.vHipAngle_.y * fSide, stHold.vHipAngle_.z * fSide);
			const XMVECTOR vGrip = XMVectorSet(stView.afGripRight_[0] * fSide, stView.afGripRight_[1], stView.afGripRight_[2], 0.0f);
			const XMVECTOR vHipGrip = XMVectorSet(stHold.vHipGrip_.x * fSide, stHold.vHipGrip_.y, stHold.vHipGrip_.z, 0.0f);
			const XMVECTOR vHipPosition = XMVectorSubtract(vHipGrip, XMVector3Rotate(vGrip, qHip));

			/* 覗き込み: 照準を画面の中心、目から決まった距離へ。銃はまっすぐ前へ向ける。*/
			XMVECTOR vAdsPosition;
			XMVECTOR qAds;
			if (stHold.bIsDual_)
			{
				/* 二丁持ちは照準を覗けないので、両手を少し前へ突き出して中央へ寄せる。*/
				const XMVECTOR vAdsGrip = XMVectorSet(stStatus.fDualSpread_ * fSide, stHold.vHipGrip_.y + 4.0f, stHold.vHipGrip_.z + 6.0f, 0.0f);
				vAdsPosition = XMVectorSubtract(vAdsGrip, XMVector3Rotate(vGrip, qHip));
				qAds = qHip;
			}
			else
			{
				vAdsPosition = XMVectorSubtract(XMVectorSet(0.0f, 0.0f, stView.fAdsDistance_, 0.0f), LoadFloat3(stView.afSight_));
				qAds = XMQuaternionIdentity();
			}
			XMVECTOR vPosition = XMVectorLerp(vHipPosition, vAdsPosition, fAds);
			XMVECTOR qRotation = XMQuaternionNormalize(XMQuaternionSlerp(qHip, qAds, fAds));

			/*
			 * リロード: 抜く(下げて傾ける)→挿す(突き上げ)→構え直す(行き過ぎ)。グリップを支点に回す。
			 * 腕で持つ銃は顔に近いので、持ち方ごとの倍率で動きを抑える(画面の外へ出ないように)。
			 */
			const float fReload = (pWeapon != nullptr) ? pWeapon->GetReloadRate() : 0.0f;
			const float fLower = SmoothStep(0.0f, RELOAD_PULL_END, fReload) - SmoothStep(RELOAD_RAISE_START, RELOAD_RAISE_END, fReload);
			const float fInsert = PulseCurve(RELOAD_INSERT_START, RELOAD_INSERT_END, fReload);
			const float fSettle = PulseCurve(RELOAD_SETTLE_START, 1.0f, fReload);
			const nsData::ReloadMotionStatus& stReload = stPlayerStatus.stReloadMotion_;
			{
				const XMVECTOR vPivot = XMVectorAdd(vPosition, XMVector3Rotate(vGrip, qRotation));
				const float fPitch = (-XMConvertToDegrees(stReload.fLowerAngle_) * fLower + XMConvertToDegrees(stReload.fInsertAngle_) * fInsert) * stHold.fReloadAngleRate_;
				const float fRoll = XMConvertToDegrees(stReload.fRollAngle_) * fLower * fSide * stHold.fReloadAngleRate_;
				RotateAbout(vPosition, qRotation, vPivot, GunAngles(fPitch, 0.0f, -fRoll));
				vPosition = XMVectorAdd(vPosition, XMVectorScale(XMVectorSet(
					-stReload.fPullRight_ * fLower * fSide,
					-stReload.fLowerDown_ * fLower + stReload.fInsertUp_ * fInsert + stReload.fSettleUp_ * fSettle,
					-stReload.fPullBack_ * fLower, 0.0f), stHold.fReloadOffsetRate_));
			}

			/* 走っている間・回復中は構えを解き、持ち替えた直後は下から持ち上げる。*/
			{
				const float fLowerRate = pPlayer_->GetLowerRate();
				const float fDeploy = SmoothStep(0.0f, 1.0f, (pWeapon != nullptr) ? pWeapon->GetDeployRemainRate() : 0.0f);
				const XMVECTOR vPivot = XMVectorAdd(vPosition, XMVector3Rotate(vGrip, qRotation));
				RotateAbout(vPosition, qRotation, vPivot, GunAngles(-SPRINT_LOWER_DEGREE * fLowerRate - DEPLOY_LOWER_DEGREE * fDeploy, -SPRINT_LOWER_YAW_DEGREE * fLowerRate * fSide, -SPRINT_LOWER_ROLL_DEGREE * fLowerRate * fSide));
				vPosition = XMVectorAdd(vPosition, XMVectorSet(-SPRINT_LOWER_IN * fLowerRate * fSide, -SPRINT_LOWER_DOWN * fLowerRate - DEPLOY_LOWER_DOWN * fDeploy, 0.0f, 0.0f));
			}

			/* 撃った反動(手前へ下がって跳ね上がる)と、突き飛ばし(前へ突き出して銃口を上げる)。*/
			{
				const float fKick = pPlayer_->GetWeaponKickBack() * (1.0f - (1.0f - ADS_KICK_RATE) * fAds);
				const float fShove = pPlayer_->GetShoveMotion();
				const XMVECTOR vPivot = XMVectorAdd(vPosition, XMVector3Rotate(vGrip, qRotation));
				RotateAbout(vPosition, qRotation, vPivot, GunAngles(KICK_PITCH_PER_UNIT * fKick + SHOVE_PITCH_DEGREE * fShove, 0.0f, 0.0f));
				vPosition = XMVectorAdd(vPosition, XMVectorSet(0.0f,
					stPlayerStatus.fShoveMotionUp_ * fShove,
					-KICK_BACK_RATE * fKick + stPlayerStatus.fShoveMotionForward_ * fShove, 0.0f));
			}

			/*
			 * 視点を振ったときの遅れと、歩きのボブ(今までの銃と同じ値)。
			 * カメラ自体の上下動は目の位置に入っているので、ここで足すのは「体に遅れて銃が振れる」ぶん。
			 * 覗き込み中は銃の揺れを止める。
			 */
			{
				const nsData::ViewShakeStatus& stShake = stPlayerStatus.stViewShake_;
				const float fBobAmp = (pPlayer_->IsSprinting() ? stShake.fBobSprintAmp_ : stShake.fBobWalkAmp_) * pPlayer_->GetBobWeight() * (1.0f - fAds);
				const float fPhase = pPlayer_->GetBobTimer() - stShake.fBobPhaseLag_;
				const float fBobRight = sinf(fPhase) * fBobAmp;
				const float fBobUp = sinf(fPhase * 2.0f) * fBobAmp * stShake.fBobWeaponUpRate_;
				vPosition = XMVectorAdd(vPosition, XMVectorSet(pPlayer_->GetSwayRight() + fBobRight, pPlayer_->GetSwayUp() + fBobUp, 0.0f, 0.0f));

				const XMVECTOR vPivot = XMVectorAdd(vPosition, XMVector3Rotate(vGrip, qRotation));
				RotateAbout(vPosition, qRotation, vPivot, GunAngles(0.0f, 0.0f, -XMConvertToDegrees(pPlayer_->GetSwayRight() * stShake.fSwayRollRate_)));
			}

			vOutPosition = vPosition;
			qOutRotation = qRotation;
		}


		XMVECTOR PlayerViewModel::ToModel(FXMVECTOR vCamera) const
		{
			/* カメラ空間 → モデル空間: 目のずらしを戻し、倍率を戻し、向きを読み替えて、目の位置へ足す。*/
			const XMVECTOR vLocal = XMVectorScale(XMVectorSubtract(vCamera, XMLoadFloat3(&vEyeOffset_)), 1.0f / fModelScale_);
			return XMVectorAdd(XMLoadFloat3(&vEye_), FlipVector(vLocal));
		}


		XMVECTOR PlayerViewModel::CalcWristTarget(const ArmBones& stArm, FXMVECTOR vAnchor, FXMVECTOR qHand, float fDepth) const
		{
			/* 手の基準点(基準姿勢)を、手首から見た向きのまま qHand で回して、anchor から引く。*/
			const XMVECTOR vReference = XMVectorAdd(XMLoadFloat3(&stArm.vKnuckles_), XMVectorScale(XMLoadFloat3(&stArm.vPalmNormal_), fDepth / fModelScale_));
			const XMVECTOR vOffset = XMVectorSubtract(vReference, XMLoadFloat3(&stArm.vWristRest_));
			return XMVectorSubtract(vAnchor, XMVector3Rotate(vOffset, qHand));
		}


		XMVECTOR PlayerViewModel::CalcPole(const ArmBones& stArm) const
		{
			const XMVECTOR vUpper = XMLoadFloat3(&stPose_.GetGlobalPosition(stArm.iUpper_));
			const XMVECTOR vLower = XMLoadFloat3(&stPose_.GetGlobalPosition(stArm.iLower_));
			const XMVECTOR vWrist = XMLoadFloat3(&stPose_.GetGlobalPosition(stArm.iWrist_));
			const XMVECTOR vLine = XMVector3Normalize(XMVectorSubtract(vWrist, vUpper));
			const XMVECTOR vElbow = XMVectorSubtract(vLower, vUpper);
			return XMVectorSubtract(vElbow, XMVectorMultiply(vLine, XMVector3Dot(vElbow, vLine)));
		}


		void PlayerViewModel::SolveArm(const ArmBones& stArm, FXMVECTOR vWristTarget, FXMVECTOR qHand, FXMVECTOR vPole)
		{
			XMVECTOR vUpper = XMLoadFloat3(&stPose_.GetGlobalPosition(stArm.iUpper_));
			XMVECTOR vLower = XMLoadFloat3(&stPose_.GetGlobalPosition(stArm.iLower_));
			XMVECTOR vWrist = XMLoadFloat3(&stPose_.GetGlobalPosition(stArm.iWrist_));
			const float fUpperLength = XMVectorGetX(XMVector3Length(XMVectorSubtract(vLower, vUpper)));
			const float fLowerLength = XMVectorGetX(XMVector3Length(XMVectorSubtract(vWrist, vLower)));
			const XMVECTOR vToTarget = XMVectorSubtract(vWristTarget, vUpper);
			float fDistance = XMVectorGetX(XMVector3Length(vToTarget));
			if (fDistance < 1.0e-6f || fUpperLength < 1.0e-6f || fLowerLength < 1.0e-6f)
				return;

			/* 肩から目標への向きと、そこからひじを出す向き(VPD の肘の向き)。届かない目標は届く所までにする。*/
			const XMVECTOR vDirection = XMVectorScale(vToTarget, 1.0f / fDistance);
			const float fMinDistance = fabsf(fUpperLength - fLowerLength) + IK_MIN_GAP;
			const float fMaxDistance = (fUpperLength + fLowerLength) * IK_REACH_RATE;
			fDistance = (fDistance < fMinDistance) ? fMinDistance : ((fDistance > fMaxDistance) ? fMaxDistance : fDistance);
			const float fAlong = (fUpperLength * fUpperLength + fDistance * fDistance - fLowerLength * fLowerLength) / (2.0f * fDistance);
			const float fHeight = sqrtf((std::max)(0.0f, fUpperLength * fUpperLength - fAlong * fAlong));
			XMVECTOR vBend = XMVectorSubtract(vPole, XMVectorMultiply(vDirection, XMVector3Dot(vPole, vDirection)));
			if (XMVectorGetX(XMVector3LengthSq(vBend)) < DEGENERATE_EPSILON)
			{
				const XMVECTOR vDown = XMVectorSet(0.0f, -1.0f, 0.0f, 0.0f);
				vBend = XMVectorSubtract(vDown, XMVectorMultiply(vDirection, XMVector3Dot(vDown, vDirection)));
			}
			vBend = XMVector3Normalize(vBend);
			const XMVECTOR vElbow = XMVectorAdd(vUpper, XMVectorAdd(XMVectorScale(vDirection, fAlong), XMVectorScale(vBend, fHeight)));

			/* 上腕: 今のひじの向き → 目標のひじの向き。*/
			{
				const XMVECTOR qDelta = RotationBetween(XMVectorSubtract(vLower, vUpper), XMVectorSubtract(vElbow, vUpper));
				const XMVECTOR qGlobal = XMLoadFloat4(&stPose_.GetGlobalRotation(stArm.iUpper_));
				XMFLOAT4 qNew;
				XMStoreFloat4(&qNew, XMQuaternionNormalize(XMQuaternionMultiply(qGlobal, qDelta)));
				stPose_.SetGlobalRotation(stArm.iUpper_, qNew);
			}

			/* 前腕: 今の手首の向き → 目標の手首の向き。*/
			{
				vLower = XMLoadFloat3(&stPose_.GetGlobalPosition(stArm.iLower_));
				vWrist = XMLoadFloat3(&stPose_.GetGlobalPosition(stArm.iWrist_));
				const XMVECTOR qDelta = RotationBetween(XMVectorSubtract(vWrist, vLower), XMVectorSubtract(vWristTarget, vLower));
				const XMVECTOR qGlobal = XMLoadFloat4(&stPose_.GetGlobalRotation(stArm.iLower_));
				XMFLOAT4 qNew;
				XMStoreFloat4(&qNew, XMQuaternionNormalize(XMQuaternionMultiply(qGlobal, qDelta)));
				stPose_.SetGlobalRotation(stArm.iLower_, qNew);
			}

			/* 手首: 前腕の軸まわりのひねりは手捩へ入れ、残りを手首へ(手首だけがねじれないように)。*/
			if (stArm.iTwist_ >= 0)
			{
				const XMVECTOR qElbow = XMLoadFloat4(&stPose_.GetGlobalRotation(stArm.iLower_));
				const XMVECTOR qLocal = XMQuaternionNormalize(XMQuaternionMultiply(qHand, XMQuaternionConjugate(qElbow)));
				const XMVECTOR qTwist = TwistAbout(qLocal, XMLoadFloat3(&stArm.vForearmAxis_));
				XMFLOAT4 qNew;
				XMStoreFloat4(&qNew, XMQuaternionNormalize(XMQuaternionMultiply(qTwist, qElbow)));
				stPose_.SetGlobalRotation(stArm.iTwist_, qNew);
			}
			XMFLOAT4 qWristNew;
			XMStoreFloat4(&qWristNew, qHand);
			stPose_.SetGlobalRotation(stArm.iWrist_, qWristNew);
		}


		void PlayerViewModel::MirrorRightFingersToLeft()
		{
			for (const auto& stPair : vecFingerPair_)
			{
				XMFLOAT4 qMirror;
				XMStoreFloat4(&qMirror, MirrorRotation(XMLoadFloat4(&stPose_.GetLocalRotation(stPair.first))));
				stPose_.SetLocalRotation(stPair.second, qMirror);
			}
		}


		void PlayerViewModel::PlaceModel()
		{
			/*
			 * モデル空間 → ワールド: (p - 目) を Y 軸まわりに 180 度回して倍率を掛け、目のずらしを足し、カメラで回して置く。
			 * PMXRender のルートは「倍率 → 回転 → 移動」なので、目のぶんは移動へまとめる。
			 */
			const XMVECTOR qCamera = XMLoadFloat4(&qCamera_.vec);
			const XMVECTOR qFlip = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);	/* Y 軸まわり 180 度。*/
			const XMVECTOR qRoot = XMQuaternionNormalize(XMQuaternionMultiply(qFlip, qCamera));
			const XMVECTOR vEye = XMVectorScale(XMLoadFloat3(&vEye_), fModelScale_);
			XMVECTOR vRoot = XMVectorAdd(LoadVector3(vCameraPosition_), XMVector3Rotate(XMLoadFloat3(&vEyeOffset_), qCamera));
			vRoot = XMVectorSubtract(vRoot, XMVector3Rotate(vEye, qRoot));

			XMFLOAT3 vRootPosition;
			XMFLOAT4 qRootRotation;
			XMStoreFloat3(&vRootPosition, vRoot);
			XMStoreFloat4(&qRootRotation, qRoot);
			stPmxRender_.SetRootTransform(vRootPosition, qRootRotation, fModelScale_);
		}
	}
}
