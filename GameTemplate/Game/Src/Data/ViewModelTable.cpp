#include "stdafx.h"
#include "Src/Data/ViewModelTable.h"
#include "Src/Data/ParameterFile.h"

namespace
{
	const char* sPlayerStatusFilePath_ = "Assets/data/player.json";	//! 腕の設定が入っているファイル。
	const char* sViewModelNodeName_ = "viewModel";					//! 腕の設定のノード名。
	const char* sHoldsNodeName_ = "holds";							//! 持ち方の一覧のノード名。
	const char* sDefaultModelPath_ = "Assets/modelData/player/viewModel/player_arms.pmx";	//! 腕のモデルの既定のパス。
	const char* sPoseFolder_ = "Assets/modelData/player/viewModel/pose/";	//! VPD の置き場所。

	/* 持ち方の名前(JSONの "holds" の下のキー)。EnViewHoldの並び順と一致させること。*/
	const char* sViewHoldNameList_[] =
	{
		"Rifle",	//! 長物。
		"Pistol",	//! 拳銃。
		"Smg",		//! 短機関銃。
		"Dual",		//! 二丁持ち。
	};

	/* 名前の数がEnViewHold::Numと一致しているかをコンパイル時に検査する。*/
	static_assert(
		_countof(sViewHoldNameList_) == static_cast<size_t>(nsApp::nsWeapon::EnViewHold::Num),
		"sViewHoldNameList_ の要素数と EnViewHold::Num が一致していません。");

	/* 左手の置き場所の名前(JSONの "leftHand" に書く文字列)。EnViewLeftHandの並び順と一致させること。*/
	const char* sLeftHandNameList_[] =
	{
		"Gun",		//! 銃の上の場所。
		"Pose",		//! VPD の右手との位置関係のまま。
	};

	/* 名前の数がEnViewLeftHand::Numと一致しているかをコンパイル時に検査する。*/
	static_assert(
		_countof(sLeftHandNameList_) == static_cast<size_t>(nsApp::nsData::EnViewLeftHand::Num),
		"sLeftHandNameList_ の要素数と EnViewLeftHand::Num が一致していません。");

	/**
	 * @struct HoldDefault
	 * @brief  持ち方ごとの既定値。JSONが読めないときに使うフォールバック(値は player.json と同じにしておく)。
	 */
	struct HoldDefault
	{
		const char* pPoseFile_;			//! 腰だめの VPD(sPoseFolder_ からの名前)。
		const char* pAdsPoseFile_;		//! 覗き込みの VPD。空なら腰だめと同じ。
		float afHipGrip_[3];			//! 右手のグリップを置く場所。
		float afHipAngle_[3];			//! 銃の傾き(度)。
		float afEyeOffset_[3];			//! 腰だめの目のずらし。
		float afAdsEyeOffset_[3];		//! 覗き込みの目のずらし。
		float fReloadOffsetRate_;		//! リロードで動かす距離の倍率。
		float fReloadAngleRate_;		//! リロードで傾ける角度の倍率。
		float fRightGripDepth_;			//! 右手の握りの深さ。
		float fLeftGripDepth_;			//! 左手の握りの深さ。
		nsApp::nsData::EnViewLeftHand enLeftHand_;	//! 左手の置き場所。
		bool bIsTwoHanded_;				//! 左手も添えるか。
		bool bIsDual_;					//! 二丁持ちか。
	};

	/* 持ち方ごとの既定値。EnViewHoldの並び順と一致させること。*/
	const HoldDefault HOLD_DEFAULT_TABLE[] =
	{
		/* Rifle */
		{ u8"デフォ子_小銃_立射.vpd", "", { 12.0f, -17.0f, 26.0f }, { 2.0f, -4.0f, 6.0f }, { 0.0f, -3.0f, 20.0f }, { 0.0f, 0.0f, 0.0f }, 0.4f, 0.7f, 2.0f, 2.5f, nsApp::nsData::EnViewLeftHand::Gun, true, false },
		/* Pistol */
		{ u8"デフォ子_拳銃_立射2.vpd", u8"デフォ子_拳銃_立射1.vpd", { 9.0f, -15.0f, 30.0f }, { 2.0f, -3.0f, 6.0f }, { 0.0f, -3.0f, 14.0f }, { 0.0f, 0.0f, 2.0f }, 0.3f, 0.7f, 1.6f, 2.5f, nsApp::nsData::EnViewLeftHand::Pose, true, false },
		/* Smg */
		{ u8"デフォ子_拳銃_立射2.vpd", u8"デフォ子_拳銃_立射1.vpd", { 10.0f, -16.0f, 28.0f }, { 2.0f, -3.0f, 6.0f }, { 0.0f, -3.0f, 16.0f }, { 0.0f, 0.0f, 2.0f }, 0.35f, 0.7f, 1.8f, 2.2f, nsApp::nsData::EnViewLeftHand::Gun, true, false },
		/* Dual */
		{ u8"デフォ子_拳銃_立射2.vpd", "", { 14.0f, -16.0f, 30.0f }, { 2.0f, -4.0f, 8.0f }, { 0.0f, -3.0f, 14.0f }, { 0.0f, -2.0f, 10.0f }, 0.3f, 0.7f, 1.6f, 1.6f, nsApp::nsData::EnViewLeftHand::Gun, false, true },
	};

	/* 表の行数がEnViewHold::Numと一致しているかをコンパイル時に検査する。*/
	static_assert(
		_countof(HOLD_DEFAULT_TABLE) == static_cast<size_t>(nsApp::nsWeapon::EnViewHold::Num),
		"HOLD_DEFAULT_TABLE の行数と EnViewHold::Num が一致していません。");

	nsApp::nsData::ViewModelStatus stViewModelStatus_;	//! 読み込んだ腕の設定。
	bool bIsLoaded_ = false;							//! JSONの読み込みを済ませたか。

	/**
	 * @brief 3つの小数の配列を Vector3 にする。
	 * @param afValue 配列。
	 * @return Vector3。
	 */
	Vector3 ToVector3(const float afValue[3])
	{
		return Vector3(afValue[0], afValue[1], afValue[2]);
	}

	/**
	 * @brief JSONの [x, y, z] を Vector3 として読む。無ければ今の値のまま。
	 * @param stFile  読み込み位置を合わせたJSONファイル。
	 * @param pKey    キー。
	 * @param vValue  読み込み先(既定値を入れておく)。
	 */
	void ReadVector3(const nsApp::nsData::ParameterFile& stFile, const char* pKey, Vector3& vValue)
	{
		float afValue[3] = { vValue.x, vValue.y, vValue.z };
		if (stFile.GetFloatArray(pKey, afValue, 3))
			vValue = ToVector3(afValue);
	}

	/**
	 * @brief 全部を既定値で埋める。
	 */
	void BuildDefaults()
	{
		stViewModelStatus_ = nsApp::nsData::ViewModelStatus();
		stViewModelStatus_.sModelPath_ = sDefaultModelPath_;

		const int iNumHold = static_cast<int>(nsApp::nsWeapon::EnViewHold::Num);
		for (int i = 0; i < iNumHold; i++)
		{
			const HoldDefault& stDefault = HOLD_DEFAULT_TABLE[i];
			nsApp::nsData::ViewHoldStatus& stHold = stViewModelStatus_.aHolds_[i];
			stHold.sPosePath_ = std::string(sPoseFolder_) + stDefault.pPoseFile_;
			stHold.sAdsPosePath_ = (stDefault.pAdsPoseFile_[0] != '\0') ? (std::string(sPoseFolder_) + stDefault.pAdsPoseFile_) : std::string();
			stHold.vHipGrip_ = ToVector3(stDefault.afHipGrip_);
			stHold.vHipAngle_ = ToVector3(stDefault.afHipAngle_);
			stHold.vEyeOffset_ = ToVector3(stDefault.afEyeOffset_);
			stHold.vAdsEyeOffset_ = ToVector3(stDefault.afAdsEyeOffset_);
			stHold.fReloadOffsetRate_ = stDefault.fReloadOffsetRate_;
			stHold.fReloadAngleRate_ = stDefault.fReloadAngleRate_;
			stHold.fRightGripDepth_ = stDefault.fRightGripDepth_;
			stHold.fLeftGripDepth_ = stDefault.fLeftGripDepth_;
			stHold.enLeftHand_ = stDefault.enLeftHand_;
			stHold.bIsTwoHanded_ = stDefault.bIsTwoHanded_;
			stHold.bIsDual_ = stDefault.bIsDual_;
		}
	}

	/**
	 * @brief JSONの持ち方1つぶんで既定値を上書きする。
	 * @param stFile 読み込み位置を対象の持ち方に合わせたJSONファイル。
	 * @param stHold 上書きする持ち方。
	 */
	void OverwriteHold(const nsApp::nsData::ParameterFile& stFile, nsApp::nsData::ViewHoldStatus& stHold)
	{
		stHold.sPosePath_ = stFile.GetString("pose", stHold.sPosePath_.c_str());
		stHold.sAdsPosePath_ = stFile.GetString("adsPose", stHold.sAdsPosePath_.c_str());
		ReadVector3(stFile, "hipGrip", stHold.vHipGrip_);
		ReadVector3(stFile, "hipAngle", stHold.vHipAngle_);
		ReadVector3(stFile, "eyeOffset", stHold.vEyeOffset_);
		ReadVector3(stFile, "adsEyeOffset", stHold.vAdsEyeOffset_);
		stHold.fReloadOffsetRate_ = stFile.GetFloat("reloadOffsetRate", stHold.fReloadOffsetRate_);
		stHold.fReloadAngleRate_ = stFile.GetFloat("reloadAngleRate", stHold.fReloadAngleRate_);
		stHold.fRightGripDepth_ = stFile.GetFloat("rightGripDepth", stHold.fRightGripDepth_);
		stHold.fLeftGripDepth_ = stFile.GetFloat("leftGripDepth", stHold.fLeftGripDepth_);
		stHold.bIsTwoHanded_ = stFile.GetBool("twoHanded", stHold.bIsTwoHanded_);
		stHold.bIsDual_ = stFile.GetBool("dual", stHold.bIsDual_);

		/* 左手の置き場所は名前で書く。一覧に無い名前なら既定値のままにする。*/
		const int iLeftHand = static_cast<int>(stHold.enLeftHand_);
		const std::string sLeftHand = stFile.GetString("leftHand", sLeftHandNameList_[iLeftHand]);
		for (int i = 0; i < static_cast<int>(_countof(sLeftHandNameList_)); i++)
		{
			if (sLeftHand == sLeftHandNameList_[i])
				stHold.enLeftHand_ = static_cast<nsApp::nsData::EnViewLeftHand>(i);
		}
	}
}


namespace nsApp
{
	namespace nsData
	{
		void ViewModelTable::Load()
		{
			/* まず既定値で埋める。JSONが無くても、この値でそのまま遊べる。*/
			BuildDefaults();
			bIsLoaded_ = true;

			/* JSONを開いて腕の設定へ潜る。無ければ既定値のままにする。*/
			ParameterFile stFile;
			if (!stFile.Load(sPlayerStatusFilePath_) || !stFile.Enter(sViewModelNodeName_))
			{
				DebugPrintW(L"[ViewModelTable] player.json に viewModel が無いので既定値を使います。\n");
				return;
			}

			stViewModelStatus_.sModelPath_ = stFile.GetString("modelPath", stViewModelStatus_.sModelPath_.c_str());
			stViewModelStatus_.fScale_ = stFile.GetFloat("scale", stViewModelStatus_.fScale_);
			stViewModelStatus_.fDualSpread_ = stFile.GetFloat("dualSpread", stViewModelStatus_.fDualSpread_);
			stViewModelStatus_.fLightBoost_ = stFile.GetFloat("lightBoost", stViewModelStatus_.fLightBoost_);

			/* 持ち方ごとに、名前が一致するノードの内容で既定値を上書きする。*/
			if (!stFile.Enter(sHoldsNodeName_))
				return;

			const int iNumHold = static_cast<int>(nsWeapon::EnViewHold::Num);
			for (int i = 0; i < iNumHold; i++)
			{
				if (!stFile.Enter(sViewHoldNameList_[i]))
					continue;

				OverwriteHold(stFile, stViewModelStatus_.aHolds_[i]);
				stFile.Leave();
			}
		}


		const ViewModelStatus& ViewModelTable::Get()
		{
			/* 初回の呼び出しでJSONを読み込む。*/
			if (!bIsLoaded_)
				Load();

			return stViewModelStatus_;
		}
	}
}
