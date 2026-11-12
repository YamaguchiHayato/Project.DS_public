#include "stdafx.h"
#include "WinningLiveTable.h"
#include "ParameterFile.h"

namespace
{
	const char* sWinningLiveFilePath_ = "Assets/data/winningLive.json";	//! 設定のファイル。
	const char* sDancersNodeName_ = "dancers";		//! 1人ずつの設定の配列。
	const char* sFormationNodeName_ = "formation";	//! 自動の並びの設定。
	const char* sMusicNodeName_ = "music";			//! 曲の設定。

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
			if (!stFile.Load(sWinningLiveFilePath_))
			{
				DebugPrintW(L"[WinningLiveTable] winningLive.json を読めないので既定値を使います。\n");
				return stStatus;
			}

			/* 人数と、全員共通の既定値。人数は 1〜上限に収める。*/
			stStatus.iDancerCount_ = stFile.GetInt("dancerCount", stStatus.iDancerCount_);
			stStatus.iDancerCount_ = (std::max)(1, (std::min)(stStatus.iDancerCount_, iMaxDancerCount_));
			stStatus.iPhysicsCount_ = (std::max)(0, stFile.GetInt("physicsCount", stStatus.iPhysicsCount_));
			stStatus.sDefaultModelPath_ = stFile.GetString("defaultModel", stStatus.sDefaultModelPath_.c_str());
			stStatus.sDefaultMotionPath_ = stFile.GetString("defaultMotion", stStatus.sDefaultMotionPath_.c_str());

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

			/* 1人ずつ。人数より多く書かれていても、人数ぶんだけ読む。*/
			const int iWritten = (std::min)(stFile.GetArraySize(sDancersNodeName_), stStatus.iDancerCount_);
			for (int i = 0; i < iWritten; i++)
			{
				LiveDancerStatus stDancer;
				if (stFile.EnterArrayElement(sDancersNodeName_, i))
				{
					ReadDancer(stFile, stDancer);
					stFile.Leave();
				}
				stStatus.vecDancers_.push_back(stDancer);
			}

			return stStatus;
		}
	}
}
