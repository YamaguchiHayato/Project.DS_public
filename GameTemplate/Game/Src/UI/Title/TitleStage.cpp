#include "stdafx.h"
#include "TitleStage.h"
#include "Src/Data/WeaponStatusTable.h"
#include "Src/System/ModelBounds.h"
#include <chrono>


namespace
{
	/*
	 * 立たせるモデルとモーション。
	 * @todo 使う PMX が決まったらパスを差し替える。モーションは無くても立ち姿で出る。
	 */
	const char* sModelPath_ = "Assets/modelData/title/player.pmx";	//! 立たせるモデル。
	const char* sMotionPath_ = "Assets/modelData/title/SelectPlayerAnim.vmd";	//! 待機モーション(両手で拳銃を構える静止ポーズ)。

	const DirectX::XMFLOAT3 vModelPosition_ = { 0.0f, 0.0f, 0.0f };	//! モデルを置く位置。
	const float fModelTurnDegree_ = 60.0f;	//! モデルの向き(度)。正で画面の左(メニュー側)へ向く。構えのモーション自体が右寄りを向いているので大きめに振る。
	const float fMotionFramePerSecond_ = 30.0f;	//! VMDのフレームの基準。秒へ直すのに使う。
	const float fMotionLoopBackSecond_ = 0.5f;	//! モーションの時刻がこれ以上戻ったら、繰り返しの折り返しとみなす。

	/*
	 * モデルは画面の右側に出す。
	 * モデルを右へ動かすのではなくカメラを左へずらすのは、光の当たり方を変えずに寄せられるため。
	 *
	 * 寄り引きは、モデルの実際の背丈に対する倍率で決める。
	 * 固定の距離にすると、モデルを差し替えて大きさが変わったとき画面から外れてしまうため。
	 * PMXはMMDの単位(背丈20ほど)で、tkmとは桁が違う。倍率で持つことで、どちらでも同じ絵になる。
	 *
	 * 倍率は、モデルが画面の高さの8割を占め、頭が上から3分の1あたりに来る絵から逆算している。
	 * 画角は本編より狭くして、近づいても顔が歪まないようにする。
	 */
	const float fTitleViewAngleDegree_ = 35.0f;	//! メニュー画面の画角(度)。抜けるときは元へ戻す。
	const float fCameraSideRate_ = -0.60f;	//! カメラを左へずらす量(モデルの背丈に対する倍率)。大きくするほどモデルが右へ寄る。
	const float fCameraBackRate_ = 1.98f;	//! カメラを後ろへ引く距離(同上)。
	const float fCameraUpRate_ = 0.76f;		//! カメラを持ち上げる高さ(同上)。
	const float fCameraLookRate_ = 0.76f;	//! 注視点の高さ(同上。胸から上のあたり)。
	const float fModelDefaultHeight_ = 20.0f;	//! モデルを測れなかったときに使う背丈(MMDの単位)。

	/*
	 * 手に持たせる拳銃。
	 * モデル・長さ・握る場所は weapon.json のハンドガンをそのまま使う(cm で書かれている)。
	 * PMX は MMD の単位(1 = 8cm)なので、cm から直して置く。
	 * 一人称の腕は VPD＋IK で手を銃へ寄せるが、こちらはモーションの手の形を崩さないよう、銃を手へ寄せる。
	 */
	const nsApp::nsWeapon::EnWeaponType enGunType_ = nsApp::nsWeapon::EnWeaponType::Handgun;	//! 持たせる銃。
	const float fMmdUnitPerCm_ = 1.0f / 8.0f;	//! cm を MMD の単位へ直す倍率。
	const char* sRightElbowBoneName_ = u8"右ひじ";		//! 右ひじのボーン名。
	const char* sRightWristBoneName_ = u8"右手首";		//! 右手首のボーン名。
	const char* sRightMiddleBoneName_ = u8"右中指１";	//! 右中指の付け根のボーン名。
	const float fPalmRate_ = 0.6f;	//! 手のひらの中心を、手首から中指の付け根へ向かってどれだけ進んだ所とするか。
	const float fGunPitchUpDegree_ = 6.0f;	//! 前腕の向きから銃口をどれだけ持ち上げるか(度)。手首を返して狙う形に見せる。
	const Vector3 vGripAdjust_ = { 0.0f, 0.0f, 0.0f };	//! 握る場所の微調整(銃の 右・上・前。MMDの単位)。上を足すほど銃は手の中へ沈む。

	/*
	 * 銃の輪郭を光らせるリムライト。
	 * 黒い銃が暗い廃墟の背景に溶けて見えないので、カメラから見た縁を光らせて浮かせる。
	 * 色は背景の月明かりに寄せた青白。
	 */
	const float fGunRimStrength_ = 0.9f;	//! リムライトの強さ。
	const float fGunRimPower_ = 3.0f;		//! リムライトの絞り。大きいほど縁の細いところだけが光る。
	const Vector3 vGunRimColor_ = { 0.80f, 0.88f, 1.0f };	//! リムライトの色。

	/*
	 * 左手(支える手)。
	 * 左の手のひらの中心を、右手の手のひらの中心から銃の 右・上・前 へこれだけずらした所へ寄せる。
	 * 手の向きはモーションのまま(包む形の指はそのまま使う)。
	 */
	const char* sLeftUpperArmBoneName_ = u8"左腕";		//! 左腕(上腕)のボーン名。
	const char* sLeftElbowBoneName_ = u8"左ひじ";		//! 左ひじのボーン名。
	const char* sLeftWristBoneName_ = u8"左手首";		//! 左手首のボーン名。
	const char* sLeftMiddleBoneName_ = u8"左中指１";	//! 左中指の付け根のボーン名。
	const Vector3 vSupportHandOffset_ = { -0.25f, -0.45f, 0.05f };	//! 左の手のひらを置く場所(右の手のひらから、銃の 右・上・前。MMDの単位)。
	const float fIkReachRate_ = 0.999f;		//! 腕を伸ばし切らない割合。伸ばし切るとひじの向きが定まらないため。
	const float fIkMinGap_ = 0.01f;			//! 目標が肩に近すぎるときに空ける距離(MMDの単位)。
	const float fIkEpsilon_ = 1.0e-6f;		//! 長さ・向きが無いとみなす小ささ。

	/**
	 * @brief 前腕と手から、銃の向きと握る場所(手のひらの中心)を求める。
	 * @param vElbow  ひじの位置。
	 * @param vWrist  手首の位置。
	 * @param vMiddle 中指の付け根の位置。
	 * @param qOutRotation 銃の向き。
	 * @param vOutPalm     手のひらの中心。
	 * @return 求められたら true。
	 * @details 銃口は前腕の向きから少し持ち上げる。上は真上を前腕に直交させたもの。
	 *          ワールドでもモデル空間でも同じ式で使える(ルートは Y 軸まわりにしか回さないため)。
	 */
	bool BuildGunFrame(const Vector3& vElbow, const Vector3& vWrist, const Vector3& vMiddle, Quaternion& qOutRotation, Vector3& vOutPalm)
	{
		/* 銃口は前腕の向き。腕を伸ばして構えるモーションなので、これが狙う向きになる。*/
		Vector3 vForward = vWrist - vElbow;
		if (vForward.LengthSq() <= fIkEpsilon_)
			return false;

		vForward.Normalize();

		/* 上は真上を前腕に直交させたもの。右はその2つから求める(左手系なので 上×前 が右)。*/
		Vector3 vUp = Vector3::AxisY - vForward * vForward.Dot(Vector3::AxisY);
		if (vUp.LengthSq() <= fIkEpsilon_)
			return false;

		vUp.Normalize();
		Vector3 vRight;
		vRight.Cross(vUp, vForward);

		Matrix mBasis = Matrix::Identity;
		mBasis.v[0] = Vector4(vRight.x, vRight.y, vRight.z, 0.0f);
		mBasis.v[1] = Vector4(vUp.x, vUp.y, vUp.z, 0.0f);
		mBasis.v[2] = Vector4(vForward.x, vForward.y, vForward.z, 0.0f);
		qOutRotation.SetRotation(mBasis);

		/* 手首を少し返して、銃口を持ち上げる(銃の右軸まわり。負で上を向く)。*/
		Quaternion qPitch;
		qPitch.SetRotationDegX(-fGunPitchUpDegree_);
		qOutRotation.Multiply(qPitch, qOutRotation);

		vOutPalm = vWrist + (vMiddle - vWrist) * fPalmRate_;
		return true;
	}

	/**
	 * @brief ベクトル a の向きを b の向きへ回す最短の回転。
	 * @param vFrom 回す前の向き。
	 * @param vTo   回したあとの向き。
	 * @return 回転(XMQuaternionMultiply の並びで使う)。
	 */
	DirectX::XMVECTOR RotationBetween(DirectX::FXMVECTOR vFrom, DirectX::FXMVECTOR vTo)
	{
		using namespace DirectX;
		const XMVECTOR vA = XMVector3Normalize(vFrom);
		const XMVECTOR vB = XMVector3Normalize(vTo);
		const float fDot = XMVectorGetX(XMVector3Dot(vA, vB));
		if (fDot > 1.0f - fIkEpsilon_)
			return XMQuaternionIdentity();

		XMVECTOR vAxis = XMVector3Cross(vA, vB);
		if (XMVectorGetX(XMVector3LengthSq(vAxis)) < fIkEpsilon_)
		{
			/* 真逆の向き。a に直交する軸で半回転する。*/
			vAxis = XMVector3Cross(vA, XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
			if (XMVectorGetX(XMVector3LengthSq(vAxis)) < fIkEpsilon_)
				vAxis = XMVector3Cross(vA, XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f));
		}
		return XMQuaternionRotationAxis(XMVector3Normalize(vAxis), acosf((std::max)(-1.0f, (std::min)(1.0f, fDot))));
	}

	/**
	 * @brief 上腕とひじの2本で、手首を目標へ届かせる(手首の向きは保つ)。
	 * @param stPose  解く姿勢。
	 * @param iUpper  上腕のボーン。
	 * @param iLower  ひじのボーン。
	 * @param iWrist  手首のボーン。
	 * @param vTarget 手首を持っていく位置(モデル空間)。
	 * @details ひじは今の曲がる向きのまま。手首はモデル空間での向きを解く前と同じに戻す。
	 */
	void SolveTwoBoneArm(PMXPose& stPose, int iUpper, int iLower, int iWrist, DirectX::FXMVECTOR vTarget)
	{
		using namespace DirectX;
		const XMFLOAT4 qWristKeep = stPose.GetGlobalRotation(iWrist);

		const XMVECTOR vUpper = XMLoadFloat3(&stPose.GetGlobalPosition(iUpper));
		XMVECTOR vLower = XMLoadFloat3(&stPose.GetGlobalPosition(iLower));
		XMVECTOR vWrist = XMLoadFloat3(&stPose.GetGlobalPosition(iWrist));
		const float fUpperLength = XMVectorGetX(XMVector3Length(XMVectorSubtract(vLower, vUpper)));
		const float fLowerLength = XMVectorGetX(XMVector3Length(XMVectorSubtract(vWrist, vLower)));
		const XMVECTOR vToTarget = XMVectorSubtract(vTarget, vUpper);
		float fDistance = XMVectorGetX(XMVector3Length(vToTarget));
		if (fDistance < fIkEpsilon_ || fUpperLength < fIkEpsilon_ || fLowerLength < fIkEpsilon_)
			return;

		/* 届かない目標は届く所までにする。*/
		const XMVECTOR vDirection = XMVectorScale(vToTarget, 1.0f / fDistance);
		const float fMinDistance = fabsf(fUpperLength - fLowerLength) + fIkMinGap_;
		const float fMaxDistance = (fUpperLength + fLowerLength) * fIkReachRate_;
		fDistance = (std::max)(fMinDistance, (std::min)(fMaxDistance, fDistance));

		/* ひじの位置: 肩→目標の線から、今のひじの曲がる向きへ出す(余弦定理)。*/
		const float fAlong = (fUpperLength * fUpperLength + fDistance * fDistance - fLowerLength * fLowerLength) / (2.0f * fDistance);
		const float fHeight = sqrtf((std::max)(0.0f, fUpperLength * fUpperLength - fAlong * fAlong));
		const XMVECTOR vLine = XMVector3Normalize(XMVectorSubtract(vWrist, vUpper));
		const XMVECTOR vElbowNow = XMVectorSubtract(vLower, vUpper);
		XMVECTOR vPole = XMVectorSubtract(vElbowNow, XMVectorMultiply(vLine, XMVector3Dot(vElbowNow, vLine)));
		XMVECTOR vBend = XMVectorSubtract(vPole, XMVectorMultiply(vDirection, XMVector3Dot(vPole, vDirection)));
		if (XMVectorGetX(XMVector3LengthSq(vBend)) < fIkEpsilon_)
		{
			/* 腕がまっすぐで曲がる向きが無いときは、ひじを下へ逃がす。*/
			const XMVECTOR vDown = XMVectorSet(0.0f, -1.0f, 0.0f, 0.0f);
			vBend = XMVectorSubtract(vDown, XMVectorMultiply(vDirection, XMVector3Dot(vDown, vDirection)));
		}
		vBend = XMVector3Normalize(vBend);
		const XMVECTOR vElbow = XMVectorAdd(vUpper, XMVectorAdd(XMVectorScale(vDirection, fAlong), XMVectorScale(vBend, fHeight)));

		/* 上腕: 今のひじの向き → 目標のひじの向き。*/
		{
			const XMVECTOR qDelta = RotationBetween(XMVectorSubtract(vLower, vUpper), XMVectorSubtract(vElbow, vUpper));
			XMFLOAT4 qNew;
			XMStoreFloat4(&qNew, XMQuaternionNormalize(XMQuaternionMultiply(XMLoadFloat4(&stPose.GetGlobalRotation(iUpper)), qDelta)));
			stPose.SetGlobalRotation(iUpper, qNew);
		}

		/* 前腕: 今の手首の向き → 目標の手首の向き。*/
		{
			vLower = XMLoadFloat3(&stPose.GetGlobalPosition(iLower));
			vWrist = XMLoadFloat3(&stPose.GetGlobalPosition(iWrist));
			const XMVECTOR qDelta = RotationBetween(XMVectorSubtract(vWrist, vLower), XMVectorSubtract(vTarget, vLower));
			XMFLOAT4 qNew;
			XMStoreFloat4(&qNew, XMQuaternionNormalize(XMQuaternionMultiply(XMLoadFloat4(&stPose.GetGlobalRotation(iLower)), qDelta)));
			stPose.SetGlobalRotation(iLower, qNew);
		}

		/* 手首はモーションの向きのまま(包む形を崩さない)。*/
		stPose.SetGlobalRotation(iWrist, qWristKeep);
	}

	const float fCameraNear_ = 0.1f;	//! カメラの手前の面。MMDの単位に合わせて本編より近くする。
	const float fCameraFar_ = 1000.0f;	//! カメラの奥の面。

	/**
	 * @brief 頂点を走査して、モデルの背丈を測る。
	 * @param stModel 測るモデル。
	 * @return 背丈。頂点が取れなければ0。
	 * @details PMXはY軸が上の立ち姿なので、Yの幅をそのまま背丈として使える。
	 *          一番長い辺にしないのは、両手を広げた姿勢だと横幅のほうが長くなるため。
	 */
	float MeasureModelHeight(const PMXModel& stModel)
	{
		if (stModel.vertices.empty())
			return 0.0f;

		float fMinY = stModel.vertices[0].pos[1];
		float fMaxY = fMinY;

		for (const PMXVertex& stVertex : stModel.vertices)
		{
			const float fPositionY = stVertex.pos[1];
			if (fPositionY < fMinY)
				fMinY = fPositionY;

			if (fPositionY > fMaxY)
				fMaxY = fPositionY;
		}

		return fMaxY - fMinY;
	}

	/**
	 * @brief Y軸まわりの回転を作る。
	 * @param fDegree 回す角度(度)。
	 * @return 回転。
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
	namespace nsUI
	{
		TitleStage::~TitleStage()
		{
			if (stLoadThread_.joinable())
				stLoadThread_.join();

			if (g_renderingEngine == nullptr)
				return;

			RegisterModel(false);

			g_camera3D->SetPosition(vSavedCameraPosition_);
			g_camera3D->SetTarget(vSavedCameraTarget_);
			g_camera3D->SetViewAngle(fSavedViewAngle_);
			g_camera3D->SetNear(fSavedNear_);
			g_camera3D->SetFar(fSavedFar_);
			g_camera3D->Update();
		}


		bool TitleStage::Start()
		{
			vSavedCameraPosition_ = g_camera3D->GetPosition();
			vSavedCameraTarget_ = g_camera3D->GetTarget();
			fSavedViewAngle_ = g_camera3D->GetViewAngle();
			fSavedNear_ = g_camera3D->GetNear();
			fSavedFar_ = g_camera3D->GetFar();

			bIsLoaded_ = false;
			bIsLoadingTextures_ = false;
			bIsCameraApplied_ = false;
			bRequestVisible_ = false;
			bIsWaitingDisk_ = false;
			bIsRenderInited_ = false;
			bIsDiskLoaded_ = false;
			bIsDiskValid_ = false;
			bPendingBeginLoad_ = true;
			bPendingLoadGun_ = false;
			bPendingBeginLoad_ = true;
			bIsPoseFrozen_ = false;
			return true;
		}


		void TitleStage::Update()
		{
			/*
			 * ロードはメニュー可否に関係なく進める。
			 * 表示だけ bIsVisible_ で切り替える（メニュー判定で Register を飛ばすとモデルが消える）。
			 */
			if (!bIsLoaded_)
			{
				if (bPendingBeginLoad_)
				{
					bPendingBeginLoad_ = false;
					BeginLoadModel();
					return;
				}

				if (bIsWaitingDisk_)
				{
					if (!bIsDiskLoaded_)
						return;

					if (stLoadThread_.joinable())
						stLoadThread_.join();

					bIsWaitingDisk_ = false;
					if (!bIsDiskValid_)
					{
						DebugPrintW(L"[TitleStage] PMXを読み込めなかった。パスを確認すること。\n");
						return;
					}

					RenderTarget& stMainRenderTarget = g_renderingEngine->GetMainRenderTarget();
					if (!stPmxRender_.Init(stPmxModel_, stMainRenderTarget.GetColorBufferFormat(), stMainRenderTarget.GetDepthBufferFormat()))
					{
						DebugPrintW(L"[TitleStage] PMXの描画の初期化に失敗した。\n");
						return;
					}

					bIsRenderInited_ = true;
					stPmxRender_.SetPhysicsEnabled(false);
					bIsLoadingTextures_ = true;
					return;
				}

				if (bIsLoadingTextures_)
				{
					const auto tFrame = std::chrono::steady_clock::now();
					while (stPmxRender_.UpdateLoader())
						if (std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - tFrame).count() >= 8.0f)
							return;

					bIsLoadingTextures_ = false;
					FinishLoadModel();
				}

				if (!bIsLoaded_)
					return;
			}

			if (bPendingLoadGun_)
			{
				LoadGun();
				bPendingLoadGun_ = false;
			}

			if (!bIsPoseFrozen_)
				return;

			/*
			 * カメラは隠しているあいだに済ませる。
			 * 入場の SetVisible で SetUpCamera すると TitleUI 更新が止まり、
			 * 「入ったと同時に動かせない」になる。
			 */
			if (!bIsCameraApplied_)
			{
				SetUpCamera();
				bIsCameraApplied_ = true;
			}

			/* ロード完了後に出したい希望があれば、ここで可視にする。*/
			if (bRequestVisible_ && !bIsVisible_)
				bIsVisible_ = true;

			/* 毎フレーム、見せるかどうかと登録を一致させる。*/
			RegisterModel(bIsVisible_);

			bIsGunPlaced_ = false;
			if (!bIsVisible_)
				return;

			PlaceGun();
		}


		void TitleStage::Render(RenderContext& rc)
		{
			/* モデルは描画エンジンの専用パスが描く。ここでは手に置けた銃だけを描く。*/
			if (!bIsGunPlaced_)
				return;

			stGunModel_.Draw(rc);
		}


		void TitleStage::LoadGun()
		{
			const nsApp::nsWeapon::WeaponStatus& stStatus = nsData::WeaponStatusTable::Get(enGunType_);

			/* 銃のモデルは Z 軸が上の書き出しなので、本編と同じく Y 軸を上にして読む。*/
			stGunModel_.Init(stStatus.pModelPath_, nullptr, 0, enModelUpAxisZ);

			/* 暗い背景に溶けないよう、輪郭を光らせる。*/
			stGunModel_.SetRimLight(fGunRimStrength_, fGunRimPower_, vGunRimColor_);

			/* 大きさは実寸(handLength)にする。測れなければ持たせない。*/
			const nsSystem::ModelBounds stBounds = nsSystem::MeasureModelBounds(stGunModel_.GetModel());
			const float fLongestEdge = stBounds.GetLongestEdge();
			if (!stBounds.bIsValid_ || fLongestEdge <= 0.0001f)
			{
				DebugPrintW(L"[TitleStage] 拳銃の大きさを測れなかったので、手に持たせない。\n");
				return;
			}

			vGunRawCenter_ = stBounds.GetCenter();
			fGunScale_ = stStatus.fHandLength_ * fMmdUnitPerCm_ / fLongestEdge;

			/* 握る場所は一人称の腕と同じ値(外接箱の中心からの cm)を使う。*/
			const float* pGrip = stStatus.stViewHold_.afGripRight_;
			vGunGrip_ = Vector3(pGrip[0], pGrip[1], pGrip[2]) * fMmdUnitPerCm_ + vGripAdjust_;

			/* 置き場所の基準にする右腕のボーン。1つでも無ければ持たせない。*/
			iRightElbowBone_ = stPmxRender_.FindBoneIndex(sRightElbowBoneName_);
			iRightWristBone_ = stPmxRender_.FindBoneIndex(sRightWristBoneName_);
			iRightMiddleBone_ = stPmxRender_.FindBoneIndex(sRightMiddleBoneName_);
			if (iRightElbowBone_ < 0 || iRightWristBone_ < 0 || iRightMiddleBone_ < 0)
			{
				DebugPrintW(L"[TitleStage] 右腕のボーンが見つからないので、拳銃を持たせない。\n");
				return;
			}

			bIsGunLoaded_ = true;

			/* 銃を持たせるときだけ、左手を銃へ寄せる。*/
			BuildSupportHandPose();
			PlaceGun();
		}


		void TitleStage::BuildSupportHandPose()
		{
			using namespace DirectX;

			/* モーションの1フレーム目を姿勢へ写す。名前はモーション側で正規化済み(全角ＩＫなど)。*/
			stPose_.Init(stPmxModel_);
			for (const auto& stPair : stVmdLoader_.GetBoneAnims())
			{
				const VMDBoneAnim& stAnim = stPair.second;
				if (stAnim.keyframes.empty())
					continue;

				const int iBone = stPose_.FindBone(stAnim.boneName);
				if (iBone < 0)
					continue;

				stPose_.SetLocalRotation(iBone, stAnim.keyframes.front().rot);
				stPose_.SetLocalTranslation(iBone, stAnim.keyframes.front().pos);
			}
			stPose_.Update();

			const int iRightElbow = stPose_.FindBone(sRightElbowBoneName_);
			const int iRightWrist = stPose_.FindBone(sRightWristBoneName_);
			const int iRightMiddle = stPose_.FindBone(sRightMiddleBoneName_);
			const int iLeftUpper = stPose_.FindBone(sLeftUpperArmBoneName_);
			const int iLeftElbow = stPose_.FindBone(sLeftElbowBoneName_);
			const int iLeftWrist = stPose_.FindBone(sLeftWristBoneName_);
			const int iLeftMiddle = stPose_.FindBone(sLeftMiddleBoneName_);
			if (iRightElbow < 0 || iRightWrist < 0 || iRightMiddle < 0 || iLeftUpper < 0 || iLeftElbow < 0 || iLeftWrist < 0 || iLeftMiddle < 0)
			{
				/* 腕のボーンが揃っていなければ、モーションのまま描く。ただし更新は止める。*/
				DebugPrintW(L"[TitleStage] 左腕を寄せるボーンが見つからないので、モーションのまま描く。\n");
				stPmxRender_.SetPhysicsEnabled(false);
				stPmxRender_.UpdateAnimationForced();
				stPmxRender_.FreezeStaticPose();
				bIsPoseFrozen_ = true;
				return;
			}

			/* 右手から、銃の向きと右の手のひらの中心を求める(描くときと同じ式。こちらはモデル空間)。*/
			auto ToVector = [](const XMFLOAT3& v) { return Vector3(v.x, v.y, v.z); };
			Quaternion qGun;
			Vector3 vRightPalm;
			if (!BuildGunFrame(ToVector(stPose_.GetGlobalPosition(iRightElbow)), ToVector(stPose_.GetGlobalPosition(iRightWrist)), ToVector(stPose_.GetGlobalPosition(iRightMiddle)), qGun, vRightPalm))
			{
				stPmxRender_.SetPhysicsEnabled(false);
				stPmxRender_.UpdateAnimationForced();
				stPmxRender_.FreezeStaticPose();
				bIsPoseFrozen_ = true;
				return;
			}

			/* 左の手のひらの中心を置きたい場所。*/
			Vector3 vOffset = vSupportHandOffset_;
			qGun.Apply(vOffset);
			const Vector3 vSupportPalm = vRightPalm + vOffset;

			/* 手の形はそのままに、手のひらの中心がそこへ来るよう手首ごと動かす。*/
			const Vector3 vLeftWrist = ToVector(stPose_.GetGlobalPosition(iLeftWrist));
			const Vector3 vLeftMiddle = ToVector(stPose_.GetGlobalPosition(iLeftMiddle));
			const Vector3 vLeftPalm = vLeftWrist + (vLeftMiddle - vLeftWrist) * fPalmRate_;
			const Vector3 vWristTarget = vLeftWrist + (vSupportPalm - vLeftPalm);

			SolveTwoBoneArm(stPose_, iLeftUpper, iLeftElbow, iLeftWrist, XMVectorSet(vWristTarget.x, vWristTarget.y, vWristTarget.z, 0.0f));

			stPmxRender_.SetPhysicsEnabled(false);
			stPmxRender_.SetPose(&stPose_);
			stPmxRender_.UpdateAnimationForced();
			stPmxRender_.FreezeStaticPose();
			bIsPoseFrozen_ = true;
		}


		void TitleStage::PrepareFirstPose()
		{
			/* 1回だけ姿勢を作り、以降の毎フレーム更新を止める。*/
			stPmxRender_.SetPhysicsEnabled(false);
			stPmxRender_.SyncToMusicTime(0.0f);
			stPmxRender_.UpdateAnimationForced();
			stPmxRender_.FreezeStaticPose();
			bIsPoseFrozen_ = true;
		}


		void TitleStage::PlaceGun()
		{
			if (!bIsGunLoaded_)
				return;

			/*
			 * ボーンの位置は、描画エンジンが前のフレームで求めたもの。
			 * 読み込み直後や物理の落ち着かせ中はまだ無いので、そのあいだは描かない。
			 */
			DirectX::XMFLOAT3 stElbow, stWrist, stMiddle;
			if (!stPmxRender_.GetBoneWorldPosition(iRightElbowBone_, stElbow)
				|| !stPmxRender_.GetBoneWorldPosition(iRightWristBone_, stWrist)
				|| !stPmxRender_.GetBoneWorldPosition(iRightMiddleBone_, stMiddle))
				return;

			const Vector3 vElbow(stElbow.x, stElbow.y, stElbow.z);
			const Vector3 vWrist(stWrist.x, stWrist.y, stWrist.z);
			const Vector3 vMiddle(stMiddle.x, stMiddle.y, stMiddle.z);

			Quaternion qRotation;
			Vector3 vPalm;
			if (!BuildGunFrame(vElbow, vWrist, vMiddle, qRotation, vPalm))
				return;

			/* 手のひらの中心に、銃の握る場所が来るようにする。*/
			Vector3 vGrip = vGunGrip_;
			qRotation.Apply(vGrip);
			const Vector3 vCenter = vPalm - vGrip;

			/*
			 * モデルの原点は外接箱の中心とずれているので打ち消す。
			 * 外接箱の中心は Y 軸を上にする前の座標で測っているので、本編と同じく (x, y, z) → (x, z, -y) と読み替える。
			 */
			Vector3 vOffset(vGunRawCenter_.x * fGunScale_, vGunRawCenter_.z * fGunScale_, -vGunRawCenter_.y * fGunScale_);
			qRotation.Apply(vOffset);

			stGunModel_.SetPosition(vCenter - vOffset);
			stGunModel_.SetRotation(qRotation);
			stGunModel_.SetScale(Vector3(fGunScale_, fGunScale_, fGunScale_));
			stGunModel_.Update();
			bIsGunPlaced_ = true;
		}


		void TitleStage::RegisterModel(bool bIsRegister)
		{
			/* すでにその状態なら何もしない。二重に登録したり解除したりしないため。*/
			if (bIsRegister == bIsRegistered_)
				return;

			if (bIsRegister)
				g_renderingEngine->AddPMXObject(&stPmxRender_);
			else
				g_renderingEngine->RemovePMXObject(&stPmxRender_);

			bIsRegistered_ = bIsRegister;
		}


		void TitleStage::UpdateMotion()
		{
			/* 固定済みなら更新しない。*/
			if (bIsPoseFrozen_)
				return;

			stMotionClock_.Stop();
			const float fElapsed = static_cast<float>(stMotionClock_.GetElapsed());
			const float fMotionSecond = (fMotionEndSecond_ > 0.0f) ? fmodf(fElapsed, fMotionEndSecond_) : fElapsed;
			if (fMotionSecond < fPrevMotionSecond_ - fMotionLoopBackSecond_)
				stPmxRender_.ResetPhysics();
			fPrevMotionSecond_ = fMotionSecond;
			stPmxRender_.SyncToMusicTime(fMotionSecond);
		}


		void TitleStage::SetUpCamera()
		{
			/* 注視点とカメラを同じだけ横へずらすと、正面から見たままモデルだけが画面の端へ寄る。*/
			const Vector3 vLookAt =
			{
				vModelPosition_.x + fModelHeight_ * fCameraSideRate_,
				vModelPosition_.y + fModelHeight_ * fCameraLookRate_,
				vModelPosition_.z
			};

			const Vector3 vEyePosition =
			{
				vLookAt.x,
				vModelPosition_.y + fModelHeight_ * fCameraUpRate_,
				vModelPosition_.z - fModelHeight_ * fCameraBackRate_
			};

			g_camera3D->SetTarget(vLookAt);
			g_camera3D->SetPosition(vEyePosition);
			g_camera3D->SetUp(Vector3::AxisY);
			g_camera3D->SetViewAngle(Math::DegToRad(fTitleViewAngleDegree_));

			/* MMDの単位は本編より桁が小さいので、手前と奥の面も合わせて詰める。*/
			g_camera3D->SetNear(fCameraNear_);
			g_camera3D->SetFar(fCameraFar_);
			g_camera3D->Update();
		}


		bool TitleStage::BeginLoadModel()
		{
			OutputDebugStringA("[TitleStage] BeginLoadModel\n");

			bIsDiskLoaded_ = false;
			bIsDiskValid_ = false;
			bIsWaitingDisk_ = true;

			stLoadThread_ = std::thread([this]()
				{
					OutputDebugStringA("[TitleStage] LoadFromFile start\n");

					const auto t0 = std::chrono::steady_clock::now();
					stPmxLoader_.LoadFromFile(sModelPath_, stPmxModel_);
					const float fMs = std::chrono::duration<float, std::milli>(
						std::chrono::steady_clock::now() - t0).count();

					char buf[128];
					sprintf_s(buf, "[TitleStage] LoadFromFile %.1f ms\n", fMs);
					OutputDebugStringA(buf);

					bIsDiskValid_ = !stPmxModel_.vertices.empty();
					bIsDiskLoaded_ = true;
				});

			return true;
		}


		bool TitleStage::FinishLoadModel()
		{
			const auto tAll = std::chrono::steady_clock::now();

			{
				const auto t0 = std::chrono::steady_clock::now();
				if (stVmdLoader_.Load(sMotionPath_))
				{
					stPmxRender_.AttachVMD(&stVmdLoader_);
					const float fEndFrame = stPmxRender_.GetVMDEndFrameDebug();
					fMotionEndSecond_ = (fEndFrame > 0.0f) ? (fEndFrame / fMotionFramePerSecond_) : 0.0f;
				}
				const float fMs = std::chrono::duration<float, std::milli>(
					std::chrono::steady_clock::now() - t0).count();
				char buf[128];
				sprintf_s(buf, "[TitleStage] VMD %.1f ms\n", fMs);
				OutputDebugStringA(buf);
			}

			stPmxRender_.SetEnableCameraVMD(false);
			stPmxRender_.SetMotionBlurEnable(false);
			stPmxRender_.SetAnimPlaySpeed(1.0f);
			stPmxRender_.SetRootTransform(vModelPosition_, MakeTurnY(fModelTurnDegree_));

			const float fHeight = MeasureModelHeight(stPmxModel_);
			fModelHeight_ = (fHeight > 0.0f) ? fHeight : fModelDefaultHeight_;

			/* 銃より先に姿勢を固定する。これがないと RegisterModel されずモデルが出ない。*/
			PrepareFirstPose();

			stMotionClock_.Start();
			bIsLoaded_ = true;

			/* メニュー側が出したがっていたら、ここで出す。*/
			if (bRequestVisible_)
				bIsVisible_ = true;

			bPendingLoadGun_ = true;	/* 銃は次の Update で。*/

			{
				const float fMs = std::chrono::duration<float, std::milli>(
					std::chrono::steady_clock::now() - tAll).count();
				char buf[128];
				sprintf_s(buf, "[TitleStage] FinishLoadModel total %.1f ms\n", fMs);
				OutputDebugStringA(buf);
			}
			return true;
		}


		void TitleStage::SetVisible(bool bIsVisible)
		{
			/*
			 * 重い処理はしない（カメラは Update 側で事前に済ませる）。
			 * ここはフラグと登録だけで、TitleUI の入場フレームを止めない。
			 */
			bRequestVisible_ = bIsVisible;
			if (!bIsVisible)
			{
				bIsVisible_ = false;
				bIsGunPlaced_ = false;
				RegisterModel(false);
				return;
			}

			if (!bIsLoaded_ || !bIsPoseFrozen_)
				return;

			bIsVisible_ = true;
			RegisterModel(true);
		}
	}
}
