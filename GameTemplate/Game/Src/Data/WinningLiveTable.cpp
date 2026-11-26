#include "stdafx.h"
#include "WinningLiveTable.h"
#include "ParameterFile.h"

namespace
{
	const char* sWinningLiveFilePath_ = "Assets/data/winningLive.json";				//! 設定のファイル(リポジトリで共有する)。
	const char* sWinningLiveLocalFilePath_ = "Assets/data/winningLive.local.json";	//! 自分用の上書き(.gitignore 済み。無くてよい)。
	const char* sLocalEnabledKey_ = "enabled";		//! 自分用の上書きを使うか(local の中に書く。省略で使う)。
	const char* sDancersNodeName_ = "dancers";		//! 1人ずつの設定の配列。
	const char* sFormationNodeName_ = "formation";	//! 自動の並びの設定。
	const char* sStageNodeName_ = "stage";			//! ステージのモデルの設定。
	const char* sMusicNodeName_ = "music";			//! 曲の設定。
	const char* sEndingNodeName_ = "ending";		//! 終演の設定。
	const char* sOpeningNodeName_ = "opening";		//! 幕開けの設定。
	const char* sCheerNodeName_ = "cheer";			//! 歓声の設定(ending の中)。
	const char* sCameraShiftsNodeName_ = "cameraShifts";	//! ある時間だけカメラをずらす設定の配列。
	const char* sPropsNodeName_ = "props";			//! ステージに置く小物の配列。

	/**
	 * @brief 書かれていたときだけ数を読む(書かれていないことと 0 を区別したい項目用)。
	 * @param stFile   読み込んだファイル。
	 * @param pKey     キー。
	 * @param fOut     書かれていれば値を入れる。
	 * @param bOutHas  書かれていれば true にする(書かれていなければ触らない)。
	 */
	void ReadOptionalFloat(const nsApp::nsData::ParameterFile& stFile, const char* pKey, float& fOut, bool& bOutHas)
	{
		/* 既定値を2通り渡して、どちらでも同じ値が返れば書かれている。*/
		const float fA = stFile.GetFloat(pKey, 1.0f);
		const float fB = stFile.GetFloat(pKey, 2.0f);
		if (fA != fB)
			return;

		fOut = fA;
		bOutHas = true;
	}

	const char* sSongKey_ = "song";					//! 曲のフォルダ。
	const char* sSongLiveFileName_ = "live.json";	//! 曲のフォルダに置く、曲ごとの踊り手・曲・カメラの設定。
	const char* sAssetsPrefix_ = "Assets/";			//! これで始まるパスは、曲のフォルダからの相対にしない。

	/**
	 * @brief 曲のフォルダの設定に書かれたパスを、ゲームから読めるパスにする。
	 * @param sBaseDir 曲のフォルダ。空なら何もしない(共有の設定と自分用の設定)。
	 * @param sPath    書かれていたパス。空か "Assets/" で始まればそのまま。
	 * @return 曲のフォルダからの相対パスなら、フォルダをつないだパス。
	 */
	std::string ResolvePath(const std::string& sBaseDir, const std::string& sPath)
	{
		if (sBaseDir.empty() || sPath.empty() || sPath.rfind(sAssetsPrefix_, 0) == 0)
			return sPath;

		return sBaseDir + "/" + sPath;
	}

	/**
	 * @brief 書かれていればパスを読み替え、書かれていなければ今の値を残す。
	 * @param sBaseDir 曲のフォルダ。
	 * @param sPath    書かれていたパス(書かれていなければ空)。
	 * @param sCurrent 今の値。
	 * @return 使うパス。
	 */
	std::string ResolvePath(const std::string& sBaseDir, const std::string& sPath, const std::string& sCurrent)
	{
		return sPath.empty() ? sCurrent : ResolvePath(sBaseDir, sPath);
	}

	/**
	 * @brief 1人ぶんの設定を読む。
	 * @param stFile    その人の要素へ潜ったファイル。
	 * @param sBaseDir  曲のフォルダ(パスを相対で書けるように)。共有・自分用の設定なら空。
	 * @param stOutDancer 受け取り先。
	 */
	void ReadDancer(const nsApp::nsData::ParameterFile& stFile, const std::string& sBaseDir, nsApp::nsData::LiveDancerStatus& stOutDancer)
	{
		stOutDancer.sModelPath_ = ResolvePath(sBaseDir, stFile.GetString("model", ""));
		stOutDancer.sMotionPath_ = ResolvePath(sBaseDir, stFile.GetString("motion", ""));
		stOutDancer.bHasPosition_ = stFile.GetFloatArray("position", stOutDancer.afPosition_, 3);
		stOutDancer.fTurnDegree_ = stFile.GetFloat("turn", stOutDancer.fTurnDegree_);
		stOutDancer.fMotionDelay_ = stFile.GetFloat("delay", stOutDancer.fMotionDelay_);
		stOutDancer.fMotionFps_ = (std::max)(0.0f, stFile.GetFloat("motionFps", stOutDancer.fMotionFps_));
		stFile.GetStringList("faceMotion", stOutDancer.vecFaceMotionPaths_);
		for (std::string& sFacePath : stOutDancer.vecFaceMotionPaths_)
			sFacePath = ResolvePath(sBaseDir, sFacePath);
		stOutDancer.fFaceMotionFrame_ = (std::max)(0.0f, stFile.GetFloat("faceMotionFrame", stOutDancer.fFaceMotionFrame_));

		/* ik は書かれていたときだけ使う(書かれていなければ defaultIk)。*/
		const bool bIkFalse = stFile.GetBool("ik", false);
		const bool bIkTrue = stFile.GetBool("ik", true);
		stOutDancer.bHasIk_ = bIkFalse == bIkTrue;
		stOutDancer.bIsIkEnabled_ = bIkTrue;

		/* motionArmAngle も書かれていたときだけ使う(書かれていなければ defaultMotionArmAngle)。*/
		ReadOptionalFloat(stFile, "motionArmAngle", stOutDancer.fMotionArmAngle_, stOutDancer.bHasMotionArmAngle_);
		ReadOptionalFloat(stFile, "motionLegLength", stOutDancer.fMotionLegLength_, stOutDancer.bHasMotionLegLength_);
	}

	/**
	 * @brief 読み込んだファイルの内容で設定を上書きする。書かれていない項目は今の値のまま。
	 * @param stFile    読み込んだファイル。
	 * @param sBaseDir  曲のフォルダ。曲のフォルダの live.json なら、そこからの相対パスで書ける。共有・自分用の設定なら空。
	 * @param stStatus  上書きする設定。
	 * @note  共有のファイル・曲のファイル・自分用のファイルにこれを順に掛ける。
	 *        dancers は書かれていれば(空の配列でも)丸ごと置き換える。
	 */
	void ApplyFile(nsApp::nsData::ParameterFile& stFile, const std::string& sBaseDir, nsApp::nsData::WinningLiveStatus& stStatus)
	{
		using nsApp::nsData::WinningLiveTable;

		/* 人数と、全員共通の既定値。人数は 1〜上限に収める。*/
		stStatus.iDancerCount_ = stFile.GetInt("dancerCount", stStatus.iDancerCount_);
		stStatus.iDancerCount_ = (std::max)(1, (std::min)(stStatus.iDancerCount_, WinningLiveTable::iMaxDancerCount_));
		stStatus.iPhysicsCount_ = (std::max)(0, stFile.GetInt("physicsCount", stStatus.iPhysicsCount_));
		stStatus.sDefaultModelPath_ = ResolvePath(sBaseDir, stFile.GetString("defaultModel", ""), stStatus.sDefaultModelPath_);
		stStatus.sDefaultMotionPath_ = ResolvePath(sBaseDir, stFile.GetString("defaultMotion", ""), stStatus.sDefaultMotionPath_);
		const float fDefaultMotionFps = stFile.GetFloat("defaultMotionFps", stStatus.fDefaultMotionFps_);
		if (fDefaultMotionFps > 0.0f)
			stStatus.fDefaultMotionFps_ = fDefaultMotionFps;
		stStatus.bIsDefaultIkEnabled_ = stFile.GetBool("defaultIk", stStatus.bIsDefaultIkEnabled_);
		ReadOptionalFloat(stFile, "defaultMotionArmAngle", stStatus.fDefaultMotionArmAngle_, stStatus.bHasDefaultMotionArmAngle_);
		ReadOptionalFloat(stFile, "defaultMotionLegLength", stStatus.fDefaultMotionLegLength_, stStatus.bHasDefaultMotionLegLength_);
		stStatus.sCameraMotionPath_ = ResolvePath(sBaseDir, stFile.GetString("cameraMotion", ""), stStatus.sCameraMotionPath_);
		stStatus.fCameraMotionFps_ = (std::max)(0.0f, stFile.GetFloat("cameraMotionFps", stStatus.fCameraMotionFps_));

		/* ある時間だけカメラをずらす。dancers と同じく、書かれていれば(空の配列でも)丸ごと置き換える。*/
		if (stFile.HasArray(sCameraShiftsNodeName_))
		{
			stStatus.vecCameraShifts_.clear();
			const int iWritten = stFile.GetArraySize(sCameraShiftsNodeName_);
			for (int i = 0; i < iWritten; i++)
			{
				if (!stFile.EnterArrayElement(sCameraShiftsNodeName_, i))
					continue;
				nsApp::nsData::LiveCameraShift stShift;
				stShift.fStartSecond_ = stFile.GetFloat("start", stShift.fStartSecond_);
				stShift.fEndSecond_ = stFile.GetFloat("end", stShift.fEndSecond_);
				stFile.GetFloatArray("offset", stShift.afOffset_, 3);
				stFile.Leave();
				if (stShift.fEndSecond_ > stShift.fStartSecond_)
					stStatus.vecCameraShifts_.push_back(stShift);
			}
		}

		/* ステージのモデル。*/
		if (stFile.Enter(sStageNodeName_))
		{
			stStatus.sStageModelPath_ = ResolvePath(sBaseDir, stFile.GetString("model", ""), stStatus.sStageModelPath_);
			stFile.GetFloatArray("position", stStatus.afStagePosition_, 3);
			stStatus.fStageScale_ = (std::max)(0.0001f, stFile.GetFloat("scale", stStatus.fStageScale_));
			stStatus.fStageTurnDegree_ = stFile.GetFloat("turn", stStatus.fStageTurnDegree_);
			stStatus.fStageBrightness_ = (std::max)(0.0f, stFile.GetFloat("brightness", stStatus.fStageBrightness_));
			std::vector<std::string> vecHidden;
			if (stFile.GetStringList("hideMaterials", vecHidden))
				stStatus.vecStageHiddenMaterials_ = vecHidden;
			stFile.Leave();
		}

		/* ステージに置く小物。dancers と同じく、書かれていれば(空の配列でも)丸ごと置き換える。*/
		if (stFile.HasArray(sPropsNodeName_))
		{
			stStatus.vecProps_.clear();
			const int iWritten = stFile.GetArraySize(sPropsNodeName_);
			for (int i = 0; i < iWritten; i++)
			{
				if (!stFile.EnterArrayElement(sPropsNodeName_, i))
					continue;
				nsApp::nsData::LivePropStatus stProp;
				stProp.sModelPath_ = ResolvePath(sBaseDir, stFile.GetString("model", ""), "");
				stFile.GetFloatArray("position", stProp.afPosition_, 3);
				stProp.fScale_ = (std::max)(0.0001f, stFile.GetFloat("scale", stProp.fScale_));
				stProp.fTurnDegree_ = stFile.GetFloat("turn", stProp.fTurnDegree_);
				stProp.fStartSecond_ = stFile.GetFloat("start", stProp.fStartSecond_);
				stProp.fEndSecond_ = (std::max)(0.0f, stFile.GetFloat("end", stProp.fEndSecond_));
				stProp.fFadeSecond_ = (std::max)(0.0f, stFile.GetFloat("fade", stProp.fFadeSecond_));
				stProp.fBobHeight_ = stFile.GetFloat("bob", stProp.fBobHeight_);
				stProp.fBobSpeed_ = stFile.GetFloat("bobSpeed", stProp.fBobSpeed_);
				stProp.fSwayDegree_ = stFile.GetFloat("sway", stProp.fSwayDegree_);
				stProp.fBrightness_ = (std::max)(0.0f, stFile.GetFloat("brightness", stProp.fBrightness_));
				stFile.GetStringList("glowMaterials", stProp.vecGlowMaterials_);
				stProp.fGlow_ = (std::max)(0.0f, stFile.GetFloat("glow", stProp.fGlow_));
				stProp.bIsHideNear_ = stFile.GetBool("hideNear", stProp.bIsHideNear_);
				stFile.Leave();
				if (!stProp.sModelPath_.empty())
					stStatus.vecProps_.push_back(stProp);
			}
		}

		/* 自動の並び。*/
		if (stFile.Enter(sFormationNodeName_))
		{
			stStatus.iRowGrowth_ = (std::max)(0, stFile.GetInt("rowGrowth", stStatus.iRowGrowth_));
			stStatus.fSpacingX_ = stFile.GetFloat("spacingX", stStatus.fSpacingX_);
			stStatus.fSpacingZ_ = stFile.GetFloat("spacingZ", stStatus.fSpacingZ_);
			stStatus.fRowDelay_ = stFile.GetFloat("rowDelay", stStatus.fRowDelay_);
			stFile.Leave();
		}

		/* 曲。*/
		if (stFile.Enter(sMusicNodeName_))
		{
			stStatus.sMusicPath_ = ResolvePath(sBaseDir, stFile.GetString("path", ""), stStatus.sMusicPath_);
			stStatus.fMusicVolume_ = stFile.GetFloat("volume", stStatus.fMusicVolume_);
			stStatus.fMusicOffset_ = stFile.GetFloat("offset", stStatus.fMusicOffset_);
			stStatus.fStartSecond_ = (std::max)(0.0f, stFile.GetFloat("startSecond", stStatus.fStartSecond_));
			stFile.Leave();
		}

		/* 幕開け。秒数は負にしない。*/
		if (stFile.Enter(sOpeningNodeName_))
		{
			stStatus.fOpeningBlackSecond_ = (std::max)(0.0f, stFile.GetFloat("blackUntil", stStatus.fOpeningBlackSecond_));
			stStatus.fOpeningFadeSecond_ = (std::max)(0.0f, stFile.GetFloat("fadeSecond", stStatus.fOpeningFadeSecond_));
			stFile.Leave();
		}

		/* 終演。秒数は負にしない。*/
		if (stFile.Enter(sEndingNodeName_))
		{
			stStatus.bIsEndingEnabled_ = stFile.GetBool("enabled", stStatus.bIsEndingEnabled_);
			stStatus.fEndingWhiteSecond_ = (std::max)(0.0f, stFile.GetFloat("whiteSecond", stStatus.fEndingWhiteSecond_));
			stStatus.fEndingDimSecond_ = (std::max)(0.0f, stFile.GetFloat("dimSecond", stStatus.fEndingDimSecond_));
			stStatus.fEndingFadeSecond_ = (std::max)(0.0f, stFile.GetFloat("fadeSecond", stStatus.fEndingFadeSecond_));
			stStatus.fEndingCameraBackRate_ = (std::max)(1.0f, stFile.GetFloat("cameraBackRate", stStatus.fEndingCameraBackRate_));
			stStatus.bIsEndingEffectEnabled_ = stFile.GetBool("effects", stStatus.bIsEndingEffectEnabled_);
			stStatus.fEndingStartSecond_ = (std::max)(0.0f, stFile.GetFloat("startSecond", stStatus.fEndingStartSecond_));
			stStatus.bIsEndingFinaleEnabled_ = stFile.GetBool("finale", stStatus.bIsEndingFinaleEnabled_);
			stStatus.bIsEndingCameraPullEnabled_ = stFile.GetBool("cameraPull", stStatus.bIsEndingCameraPullEnabled_);
			if (stFile.Enter(sCheerNodeName_))
			{
				stStatus.sCheerPath_ = ResolvePath(sBaseDir, stFile.GetString("path", ""), stStatus.sCheerPath_);
				stStatus.fCheerVolume_ = stFile.GetFloat("volume", stStatus.fCheerVolume_);
				stFile.Leave();
			}
			stFile.Leave();
		}

		/* 1人ずつ。人数で切り詰めるのは、両方のファイルを読み終えてから(後のファイルで人数が変わるため)。*/
		if (stFile.HasArray(sDancersNodeName_))
		{
			stStatus.vecDancers_.clear();
			const int iWritten = (std::min)(stFile.GetArraySize(sDancersNodeName_), WinningLiveTable::iMaxDancerCount_);
			for (int i = 0; i < iWritten; i++)
			{
				nsApp::nsData::LiveDancerStatus stDancer;
				if (stFile.EnterArrayElement(sDancersNodeName_, i))
				{
					ReadDancer(stFile, sBaseDir, stDancer);
					stFile.Leave();
				}
				stStatus.vecDancers_.push_back(stDancer);
			}
		}
	}
}


namespace nsApp
{
	namespace nsData
	{
		WinningLiveStatus WinningLiveTable::Load()
		{
			/* まず既定値で埋める。ファイルが無くても、player.pmx が1人で踊るライブになる。*/
			WinningLiveStatus stStatus;

			ParameterFile stFile;
			if (stFile.Load(sWinningLiveFilePath_))
			{
				ApplyFile(stFile, "", stStatus);
				stStatus.sSongFolder_ = stFile.GetString(sSongKey_, stStatus.sSongFolder_.c_str());
			}
			else
			{
				DebugPrintW(L"[WinningLiveTable] winningLive.json を読めないので既定値を使います。\n");
			}

			/*
			 * 自分用の上書き。書いた項目だけ差し替える(曲やモデル・モーションを手元だけで変えるため)。
			 * "enabled": false なら丸ごと無視する(ファイルを残したまま、発表用の設定に戻せるように)。
			 * 曲のフォルダ(song)は自分用の方を優先するので、曲のファイルより先に読んでおく。
			 */
			ParameterFile stLocalFile;
			bool bUseLocal = false;
			if (stLocalFile.Load(sWinningLiveLocalFilePath_))
			{
				bUseLocal = stLocalFile.GetBool(sLocalEnabledKey_, true);
				if (bUseLocal)
					stStatus.sSongFolder_ = stLocalFile.GetString(sSongKey_, stStatus.sSongFolder_.c_str());
				else
					DebugPrintW(L"[WinningLiveTable] winningLive.local.json は enabled: false なので使いません。\n");
			}

			/* 曲のフォルダの live.json。末尾の / は付けても付けなくてもよい。*/
			while (!stStatus.sSongFolder_.empty() && (stStatus.sSongFolder_.back() == '/' || stStatus.sSongFolder_.back() == '\\'))
				stStatus.sSongFolder_.pop_back();
			if (!stStatus.sSongFolder_.empty())
			{
				const std::string sSongLivePath = stStatus.sSongFolder_ + "/" + sSongLiveFileName_;
				ParameterFile stSongFile;
				if (stSongFile.Load(sSongLivePath.c_str()))
				{
					DebugPrint("[WinningLiveTable] 曲の設定で上書きします: %s\n", sSongLivePath.c_str());
					ApplyFile(stSongFile, stStatus.sSongFolder_, stStatus);
				}
				else
				{
					DebugPrint("[WinningLiveTable] 曲の設定を読めません: %s\n", sSongLivePath.c_str());
				}
			}

			/* 自分用の設定は最後に重ねる(曲の設定の一部だけ手元で変えられるように)。*/
			if (bUseLocal)
			{
				DebugPrintW(L"[WinningLiveTable] winningLive.local.json で上書きします。\n");
				ApplyFile(stLocalFile, "", stStatus);
			}

			/* 人数より多く書かれていても、人数ぶんだけ使う。*/
			if (static_cast<int>(stStatus.vecDancers_.size()) > stStatus.iDancerCount_)
				stStatus.vecDancers_.resize(static_cast<size_t>(stStatus.iDancerCount_));

			return stStatus;
		}
	}
}
