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
	const char* sMusicNodeName_ = "music";			//! 曲の設定。
	const char* sEndingNodeName_ = "ending";		//! 終演の設定。
	const char* sCheerNodeName_ = "cheer";			//! 歓声の設定(ending の中)。

	/**
	 * @brief 1人ぶんの設定を読む。
	 * @param stFile    その人の要素へ潜ったファイル。
	 * @param stOutDancer 受け取り先。
	 */
	void ReadDancer(const nsApp::nsData::ParameterFile& stFile, nsApp::nsData::LiveDancerStatus& stOutDancer)
	{
		stOutDancer.sModelPath_ = stFile.GetString("model", "");
		stOutDancer.sMotionPath_ = stFile.GetString("motion", "");
		stOutDancer.bHasPosition_ = stFile.GetFloatArray("position", stOutDancer.afPosition_, 3);
		stOutDancer.fTurnDegree_ = stFile.GetFloat("turn", stOutDancer.fTurnDegree_);
		stOutDancer.fMotionDelay_ = stFile.GetFloat("delay", stOutDancer.fMotionDelay_);
		stOutDancer.fMotionFps_ = (std::max)(0.0f, stFile.GetFloat("motionFps", stOutDancer.fMotionFps_));
		stOutDancer.sFaceMotionPath_ = stFile.GetString("faceMotion", "");

		/* ik は書かれていたときだけ使う(書かれていなければ defaultIk)。*/
		const bool bIkFalse = stFile.GetBool("ik", false);
		const bool bIkTrue = stFile.GetBool("ik", true);
		stOutDancer.bHasIk_ = bIkFalse == bIkTrue;
		stOutDancer.bIsIkEnabled_ = bIkTrue;
	}

	/**
	 * @brief 読み込んだファイルの内容で設定を上書きする。書かれていない項目は今の値のまま。
	 * @param stFile    読み込んだファイル。
	 * @param stStatus  上書きする設定。
	 * @note  本体のファイルと自分用のファイルの両方にこれを順に掛ける。
	 *        dancers は書かれていれば(空の配列でも)丸ごと置き換える。
	 */
	void ApplyFile(nsApp::nsData::ParameterFile& stFile, nsApp::nsData::WinningLiveStatus& stStatus)
	{
		using nsApp::nsData::WinningLiveTable;

		/* 人数と、全員共通の既定値。人数は 1〜上限に収める。*/
		stStatus.iDancerCount_ = stFile.GetInt("dancerCount", stStatus.iDancerCount_);
		stStatus.iDancerCount_ = (std::max)(1, (std::min)(stStatus.iDancerCount_, WinningLiveTable::iMaxDancerCount_));
		stStatus.iPhysicsCount_ = (std::max)(0, stFile.GetInt("physicsCount", stStatus.iPhysicsCount_));
		stStatus.sDefaultModelPath_ = stFile.GetString("defaultModel", stStatus.sDefaultModelPath_.c_str());
		stStatus.sDefaultMotionPath_ = stFile.GetString("defaultMotion", stStatus.sDefaultMotionPath_.c_str());
		const float fDefaultMotionFps = stFile.GetFloat("defaultMotionFps", stStatus.fDefaultMotionFps_);
		if (fDefaultMotionFps > 0.0f)
			stStatus.fDefaultMotionFps_ = fDefaultMotionFps;
		stStatus.bIsDefaultIkEnabled_ = stFile.GetBool("defaultIk", stStatus.bIsDefaultIkEnabled_);
		stStatus.sCameraMotionPath_ = stFile.GetString("cameraMotion", stStatus.sCameraMotionPath_.c_str());
		stStatus.fCameraMotionFps_ = (std::max)(0.0f, stFile.GetFloat("cameraMotionFps", stStatus.fCameraMotionFps_));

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
			stStatus.sMusicPath_ = stFile.GetString("path", stStatus.sMusicPath_.c_str());
			stStatus.fMusicVolume_ = stFile.GetFloat("volume", stStatus.fMusicVolume_);
			stStatus.fMusicOffset_ = stFile.GetFloat("offset", stStatus.fMusicOffset_);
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
			if (stFile.Enter(sCheerNodeName_))
			{
				stStatus.sCheerPath_ = stFile.GetString("path", stStatus.sCheerPath_.c_str());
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
					ReadDancer(stFile, stDancer);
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
				ApplyFile(stFile, stStatus);
			else
				DebugPrintW(L"[WinningLiveTable] winningLive.json を読めないので既定値を使います。\n");

			/*
			 * 自分用の上書き。書いた項目だけ差し替える(曲やモデル・モーションを手元だけで変えるため)。
			 * "enabled": false なら丸ごと無視する(ファイルを残したまま、発表用の設定に戻せるように)。
			 */
			ParameterFile stLocalFile;
			if (stLocalFile.Load(sWinningLiveLocalFilePath_))
			{
				if (stLocalFile.GetBool(sLocalEnabledKey_, true))
				{
					DebugPrintW(L"[WinningLiveTable] winningLive.local.json で上書きします。\n");
					ApplyFile(stLocalFile, stStatus);
				}
				else
				{
					DebugPrintW(L"[WinningLiveTable] winningLive.local.json は enabled: false なので使いません。\n");
				}
			}

			/* 人数より多く書かれていても、人数ぶんだけ使う。*/
			if (static_cast<int>(stStatus.vecDancers_.size()) > stStatus.iDancerCount_)
				stStatus.vecDancers_.resize(static_cast<size_t>(stStatus.iDancerCount_));

			return stStatus;
		}
	}
}
