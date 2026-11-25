#include "stdafx.h"
#include "LiveLightTable.h"
#include "ParameterFile.h"
#include <algorithm>
#include <sstream>

namespace
{
	const char* sLiveLightFilePath_ = "Assets/data/liveLight.json";				//! 設定のファイル(リポジトリで共有する)。
	const char* sLiveLightLocalFilePath_ = "Assets/data/liveLight.local.json";	//! 自分用の上書き(.gitignore 済み。無くてよい)。
	const char* sSongLightFileName_ = "light.json";	//! 曲のフォルダに置く、曲ごとの照明。
	const char* sLocalEnabledKey_ = "enabled";		//! 自分用の上書きを使うか(local の中に書く。省略で使う)。
	const char* sStageNodeName_ = "stage";			//! ステージの見た目。
	const char* sWallNodeName_ = "wall";			//! 奥の LED ウォール(stage の中)。
	const char* sKeyLightNodeName_ = "keyLight";	//! 踊り手に当てる光。
	const char* sAudienceNodeName_ = "audience";	//! 客席のペンライト。
	const char* sAudienceSwitchesNodeName_ = "switches";	//! 途中でペンライトの色を変えるきっかけ(audience の中)。
	const char* sStageTintsNodeName_ = "stageMaterials";	//! ステージのモデルの材質の色を変えるきっかけ。
	const char* sStageScreensNodeName_ = "stageScreens";	//! ステージのモデルの画面の材質に映像を流すきっかけ。
	const char* sScreenPatternNameList_[] = { "none", "tiles", "stars", "radial" };	//! 画面の模様の名前(PMXRender::SCREEN_* の番号の順)。
	const char* sRigsNodeName_ = "rigs";			//! 灯体のまとまりの配列。
	const char* sCuesNodeName_ = "cues";			//! きっかけの配列。
	const char* sBeamSpotNodeName_ = "beamSpot";	//! ビームに合わせて動くスポット(keyLight の中)。
	const char* sFollowSpotNodeName_ = "followSpot";	//! フォロースポット(keyLight の中)。
	const char* sFootLightNodeName_ = "footLight";	//! 足元の光(keyLight の中)。
	const char* sEffectsNodeName_ = "effects";		//! 特効。
	const char* sHazeNodeName_ = "haze";			//! ステージのモデルにかかるもや。
	const char* sDofNodeName_ = "depthOfField";		//! 被写界深度(奥のぼけ)。
	const char* sLaserTypeName_ = "laser";			//! 灯体の type でレーザーを表す名前。
	const int iMaxFollowSpotCount_ = 3;				//! フォロースポットの最大数(シーンのスポットライトの空きの数)。

	/* 特効の種類の名前。EnLiveEffect の並びと同じ順にすること。*/
	const char* sEffectNameList_[] = { "confetti", "tape", "sparks", "snow", "trees", "xmasTree", "glitter", "fog", "flame", "fall", "moon" };
	static_assert(sizeof(sEffectNameList_) / sizeof(sEffectNameList_[0]) == static_cast<size_t>(nsApp::nsData::EnLiveEffect::Num), "特効の名前の数を EnLiveEffect に合わせること。");
	const char* sDefaultAudienceColors_ = "#ff4fa0 #4fc3ff #ffffff #ffe14f #9c6bff";	//! ペンライトの既定の色。
	const char* sDefaultCueColors_ = "#ffffff";		//! きっかけに色が書かれていないときの色。

	/* 動き方の名前。EnLightPattern の並びと同じ順にすること。*/
	const char* sPatternNameList_[] = { "still", "sweep", "fan", "cross", "wave", "circle", "strobe", "chase", "blackout" };
	static_assert(sizeof(sPatternNameList_) / sizeof(sPatternNameList_[0]) == static_cast<size_t>(nsApp::nsData::EnLightPattern::Num), "動き方の名前の数を EnLightPattern に合わせること。");

	/**
	 * @brief 空白で区切った語に分ける。
	 * @param sText 分ける文字列。
	 * @return 語の並び。
	 */
	std::vector<std::string> SplitWords(const std::string& sText)
	{
		std::vector<std::string> vecWord;
		std::istringstream stStream(sText);
		std::string sWord;
		while (stStream >> sWord)
			vecWord.push_back(sWord);

		return vecWord;
	}

	/**
	 * @brief 既定の灯体(奥のトラス・左右のタワー・床の前)を作る。
	 * @return 灯体のまとまりの並び。
	 */
	std::vector<nsApp::nsData::LiveLightRig> MakeDefaultRigs()
	{
		std::vector<nsApp::nsData::LiveLightRig> vecRig(4);

		/* 奥の高いトラス。全員の上から床へ向けて振る。*/
		nsApp::nsData::LiveLightRig& stTruss = vecRig[0];
		stTruss.sName_ = "truss";
		stTruss.iCount_ = 12;

		/* 左右のタワー。横から中央へ向ける。*/
		nsApp::nsData::LiveLightRig& stLeft = vecRig[1];
		stLeft.sName_ = "sideL";
		stLeft.iCount_ = 4;
		stLeft.afFrom_[0] = -1.75f; stLeft.afFrom_[1] = 6.0f; stLeft.afFrom_[2] = 0.3f;
		stLeft.afTo_[0] = -1.75f; stLeft.afTo_[1] = 34.0f; stLeft.afTo_[2] = 0.3f;
		stLeft.afAim_[0] = 0.0f; stLeft.afAim_[1] = 10.0f; stLeft.afAim_[2] = 0.4f;
		stLeft.fAimSpread_ = 0.0f;
		stLeft.fBeamAngle_ = 8.0f;
		stLeft.fSwing_ = 0.7f;

		nsApp::nsData::LiveLightRig& stRight = vecRig[2];
		stRight = stLeft;
		stRight.sName_ = "sideR";
		stRight.afFrom_[0] = 1.75f;
		stRight.afTo_[0] = 1.75f;

		/* 床の前の縁。下から奥の上へ突き上げる。*/
		nsApp::nsData::LiveLightRig& stFront = vecRig[3];
		stFront.sName_ = "front";
		stFront.iCount_ = 8;
		stFront.afFrom_[0] = -1.1f; stFront.afFrom_[1] = 0.6f; stFront.afFrom_[2] = -0.2f;
		stFront.afTo_[0] = 1.1f; stFront.afTo_[1] = 0.6f; stFront.afTo_[2] = -0.2f;
		stFront.afAim_[0] = 0.0f; stFront.afAim_[1] = 70.0f; stFront.afAim_[2] = 1.6f;
		stFront.fAimSpread_ = 0.9f;
		stFront.fBeamAngle_ = 6.0f;
		stFront.fLength_ = 110.0f;
		stFront.fWidth_ = 0.4f;
		stFront.fHeadSize_ = 2.0f;
		stFront.fSwing_ = 0.5f;
		stFront.fIntensity_ = 0.6f;
		return vecRig;
	}

	/**
	 * @brief 灯体のまとまり1つを読む。書かれていない項目は stOutRig の値のまま。
	 */
	void ReadRig(const nsApp::nsData::ParameterFile& stFile, nsApp::nsData::LiveLightRig& stOutRig)
	{
		stOutRig.sName_ = stFile.GetString("name", stOutRig.sName_.c_str());
		stOutRig.iCount_ = (std::max)(1, stFile.GetInt("count", stOutRig.iCount_));
		stFile.GetFloatArray("from", stOutRig.afFrom_, 3);
		stFile.GetFloatArray("to", stOutRig.afTo_, 3);
		stFile.GetFloatArray("aim", stOutRig.afAim_, 3);
		stOutRig.fAimSpread_ = stFile.GetFloat("aimSpread", stOutRig.fAimSpread_);
		stOutRig.fBeamAngle_ = stFile.GetFloat("beamAngle", stOutRig.fBeamAngle_);
		stOutRig.fLength_ = stFile.GetFloat("length", stOutRig.fLength_);
		stOutRig.fWidth_ = stFile.GetFloat("width", stOutRig.fWidth_);
		stOutRig.fHeadSize_ = stFile.GetFloat("headSize", stOutRig.fHeadSize_);
		stOutRig.fIntensity_ = stFile.GetFloat("intensity", stOutRig.fIntensity_);
		stOutRig.fSwing_ = stFile.GetFloat("swing", stOutRig.fSwing_);
		stOutRig.fFanAngle_ = stFile.GetFloat("fanAngle", stOutRig.fFanAngle_);
		stOutRig.bIsLaser_ = stFile.GetString("type", stOutRig.bIsLaser_ ? sLaserTypeName_ : "beam") == sLaserTypeName_;
	}

	/**
	 * @brief 特効のきっかけ1つを読む。
	 */
	void ReadEffect(const nsApp::nsData::ParameterFile& stFile, nsApp::nsData::LiveEffectCue& stOutEffect)
	{
		stOutEffect.fTime_ = stFile.GetFloat("time", stOutEffect.fTime_);

		/* 種類は名前で書く。一覧に無い名前なら紙吹雪にする。*/
		const std::string sType = stFile.GetString("type", sEffectNameList_[0]);
		for (int i = 0; i < static_cast<int>(nsApp::nsData::EnLiveEffect::Num); i++)
		{
			if (sType == sEffectNameList_[i])
				stOutEffect.enType_ = static_cast<nsApp::nsData::EnLiveEffect>(i);
		}

		stOutEffect.fDuration_ = stFile.GetFloat("duration", stOutEffect.fDuration_);
		stOutEffect.bIsBack_ = stFile.GetString("place", "front") == "back";
		stOutEffect.iCount_ = (std::max)(0, stFile.GetInt("count", stOutEffect.iCount_));
		stOutEffect.fPower_ = stFile.GetFloat("power", stOutEffect.fPower_);
		stOutEffect.fSize_ = (std::max)(0.0f, stFile.GetFloat("size", stOutEffect.fSize_));
		stOutEffect.vecColors_ = nsApp::nsData::LiveLightTable::ParseColors(stFile.GetString("colors", ""));
		stOutEffect.bHasPosition_ = stFile.GetFloatArray("position", stOutEffect.afPosition_, 3);
		stOutEffect.fWidthRate_ = (std::max)(0.01f, stFile.GetFloat("width", stOutEffect.fWidthRate_));
	}

	/**
	 * @brief きっかけ1つを読む。
	 */
	void ReadCue(const nsApp::nsData::ParameterFile& stFile, nsApp::nsData::LiveLightCue& stOutCue)
	{
		stOutCue.fTime_ = stFile.GetFloat("time", stOutCue.fTime_);

		/* 動き方は名前で書く。一覧に無い名前なら止めておく。*/
		const std::string sPattern = stFile.GetString("pattern", sPatternNameList_[0]);
		for (int i = 0; i < static_cast<int>(nsApp::nsData::EnLightPattern::Num); i++)
		{
			if (sPattern == sPatternNameList_[i])
				stOutCue.enPattern_ = static_cast<nsApp::nsData::EnLightPattern>(i);
		}

		stOutCue.vecColors_ = nsApp::nsData::LiveLightTable::ParseColors(stFile.GetString("colors", sDefaultCueColors_));
		stOutCue.fSpeed_ = stFile.GetFloat("speed", stOutCue.fSpeed_);
		stOutCue.fIntensity_ = stFile.GetFloat("intensity", stOutCue.fIntensity_);
		stOutCue.fFade_ = stFile.GetFloat("fade", stOutCue.fFade_);
		stOutCue.bBeatFlash_ = stFile.GetBool("beatFlash", stOutCue.bBeatFlash_);
		stOutCue.bColorChase_ = stFile.GetBool("colorChase", stOutCue.bColorChase_);
		stOutCue.vecGroups_ = SplitWords(stFile.GetString("groups", ""));
		stOutCue.fAmbient_ = stFile.GetFloat("ambient", stOutCue.fAmbient_);
		stOutCue.fFollowSpot_ = stFile.GetFloat("followSpot", stOutCue.fFollowSpot_);
		stOutCue.fRim_ = stFile.GetFloat("rim", stOutCue.fRim_);
		stOutCue.fRimPower_ = stFile.GetFloat("rimPower", stOutCue.fRimPower_);
		stOutCue.vecRimColor_ = nsApp::nsData::LiveLightTable::ParseColors(stFile.GetString("rimColor", ""));
		stOutCue.fHaze_ = stFile.GetFloat("haze", stOutCue.fHaze_);
		stOutCue.vecHazeColor_ = nsApp::nsData::LiveLightTable::ParseColors(stFile.GetString("hazeColor", ""));
	}
}


namespace nsApp
{
	namespace nsData
	{
		std::vector<float> LiveLightTable::ParseColors(const std::string& sText)
		{
			/* #rrggbb を 0〜1 の r, g, b にする。形の違う語は飛ばす。*/
			std::vector<float> vecColor;
			for (const std::string& sWord : SplitWords(sText))
			{
				if (sWord.size() != 7 || sWord[0] != '#')
					continue;

				char* pEnd = nullptr;
				const unsigned long uValue = strtoul(sWord.c_str() + 1, &pEnd, 16);
				if (pEnd == nullptr || *pEnd != '\0')
					continue;

				vecColor.push_back(static_cast<float>((uValue >> 16) & 0xff) / 255.0f);
				vecColor.push_back(static_cast<float>((uValue >> 8) & 0xff) / 255.0f);
				vecColor.push_back(static_cast<float>(uValue & 0xff) / 255.0f);
			}

			return vecColor;
		}


		LiveLightStatus LiveLightTable::Load(const std::string& sSongFolder)
		{
			/* まず既定値で埋める。ファイルが無くても、既定の灯体と自動のきっかけで照らす。*/
			LiveLightStatus stStatus;
			stStatus.vecAudienceColors_ = ParseColors(sDefaultAudienceColors_);
			stStatus.vecRigs_ = MakeDefaultRigs();

			ParameterFile stFile;
			if (stFile.Load(sLiveLightFilePath_))
				ApplyFile(stFile, stStatus);
			else
				DebugPrintW(L"[LiveLightTable] liveLight.json を読めないので既定値を使います。\n");

			/* 曲ごとの照明。曲のフォルダに light.json があれば重ねる(無ければ liveLight.json のまま)。*/
			if (!sSongFolder.empty())
			{
				const std::string sSongLightPath = sSongFolder + "/" + sSongLightFileName_;
				ParameterFile stSongFile;
				if (stSongFile.Load(sSongLightPath.c_str()))
				{
					DebugPrint("[LiveLightTable] 曲の照明で上書きします: %s\n", sSongLightPath.c_str());
					ApplyFile(stSongFile, stStatus);
				}
			}

			/*
			 * 自分用の上書き。書いた項目だけ差し替える(曲に合わせた bpm やきっかけを手元だけで変えるため)。
			 * "enabled": false なら丸ごと無視する(ファイルを残したまま、発表用の設定に戻せるように)。
			 */
			ParameterFile stLocalFile;
			if (stLocalFile.Load(sLiveLightLocalFilePath_))
			{
				if (stLocalFile.GetBool(sLocalEnabledKey_, true))
				{
					DebugPrintW(L"[LiveLightTable] liveLight.local.json で上書きします。\n");
					ApplyFile(stLocalFile, stStatus);
				}
				else
				{
					DebugPrintW(L"[LiveLightTable] liveLight.local.json は enabled: false なので使いません。\n");
				}
			}

			/* きっかけは時刻の順に並べ直しておく。*/
			std::stable_sort(stStatus.vecCues_.begin(), stStatus.vecCues_.end(), [](const LiveLightCue& a, const LiveLightCue& b) { return a.fTime_ < b.fTime_; });

			return stStatus;
		}


		void LiveLightTable::ApplyFile(ParameterFile& stFile, LiveLightStatus& stStatus)
		{
			/* 拍。*/
			stStatus.fBpm_ = (std::max)(1.0f, stFile.GetFloat("bpm", stStatus.fBpm_));
			stStatus.fBeatOffset_ = stFile.GetFloat("beatOffset", stStatus.fBeatOffset_);

			/* ステージ。*/
			if (stFile.Enter(sStageNodeName_))
			{
				stFile.GetFloatArray("backdropTop", stStatus.afBackdropTop_, 3);
				stFile.GetFloatArray("backdropBottom", stStatus.afBackdropBottom_, 3);
				stFile.GetFloatArray("floorColor", stStatus.afFloorColor_, 3);
				stFile.GetFloatArray("edgeColor", stStatus.afEdgeColor_, 4);
				stStatus.fFloorMargin_ = stFile.GetFloat("floorMargin", stStatus.fFloorMargin_);
				stStatus.fFrontMargin_ = stFile.GetFloat("frontMargin", stStatus.fFrontMargin_);
				stStatus.fHaze_ = stFile.GetFloat("haze", stStatus.fHaze_);
				stStatus.fPoolIntensity_ = stFile.GetFloat("poolIntensity", stStatus.fPoolIntensity_);
				stStatus.bIsFloorEnabled_ = stFile.GetBool("floor", stStatus.bIsFloorEnabled_);
				if (stFile.Enter(sWallNodeName_))
				{
					stStatus.bIsWallEnabled_ = stFile.GetBool("enabled", stStatus.bIsWallEnabled_);
					stStatus.fWallHeight_ = stFile.GetFloat("height", stStatus.fWallHeight_);
					stStatus.fWallIntensity_ = stFile.GetFloat("intensity", stStatus.fWallIntensity_);
					stStatus.fWallSpeed_ = stFile.GetFloat("speed", stStatus.fWallSpeed_);
					stStatus.fWallCellSize_ = stFile.GetFloat("cellSize", stStatus.fWallCellSize_);
					stFile.Leave();
				}
				stFile.Leave();
			}

			/* 踊り手に当てる光。*/
			if (stFile.Enter(sKeyLightNodeName_))
			{
				stStatus.bIsKeyLightEnabled_ = stFile.GetBool("enabled", stStatus.bIsKeyLightEnabled_);
				stStatus.fKeyIntensity_ = stFile.GetFloat("intensity", stStatus.fKeyIntensity_);
				stStatus.fAmbient_ = stFile.GetFloat("ambient", stStatus.fAmbient_);
				if (stFile.Enter(sBeamSpotNodeName_))
				{
					stStatus.bIsBeamSpotEnabled_ = stFile.GetBool("enabled", stStatus.bIsBeamSpotEnabled_);
					stStatus.fBeamSpotIntensity_ = stFile.GetFloat("intensity", stStatus.fBeamSpotIntensity_);
					stFile.Leave();
				}
				if (stFile.Enter(sFollowSpotNodeName_))
				{
					stStatus.iFollowSpotCount_ = (std::clamp)(stFile.GetInt("count", stStatus.iFollowSpotCount_), 0, iMaxFollowSpotCount_);
					stStatus.fFollowSpotIntensity_ = stFile.GetFloat("intensity", stStatus.fFollowSpotIntensity_);
					const std::vector<float> vecColor = ParseColors(stFile.GetString("color", ""));
					if (vecColor.size() >= 3)
					{
						for (int i = 0; i < 3; i++)
							stStatus.afFollowSpotColor_[i] = vecColor[i];
					}
					stFile.Leave();
				}
				if (stFile.Enter(sFootLightNodeName_))
				{
					stStatus.bIsFootLightEnabled_ = stFile.GetBool("enabled", stStatus.bIsFootLightEnabled_);
					stStatus.fFootLightIntensity_ = stFile.GetFloat("intensity", stStatus.fFootLightIntensity_);
					stFile.Leave();
				}
				stFile.Leave();
			}

			/* 被写界深度。*/
			if (stFile.Enter(sDofNodeName_))
			{
				stStatus.bIsDofEnabled_ = stFile.GetBool("enabled", stStatus.bIsDofEnabled_);
				stStatus.fDofStartRate_ = (std::max)(0.0f, stFile.GetFloat("start", stStatus.fDofStartRate_));
				stStatus.fDofFullRate_ = (std::max)(0.01f, stFile.GetFloat("full", stStatus.fDofFullRate_));
				stStatus.fDofStrength_ = (std::max)(0.0f, (std::min)(1.0f, stFile.GetFloat("strength", stStatus.fDofStrength_)));
				stFile.Leave();
			}

			/* ステージのモデルにかかるもや。*/
			if (stFile.Enter(sHazeNodeName_))
			{
				stStatus.fHazeAmount_ = stFile.GetFloat("amount", stStatus.fHazeAmount_);
				const std::vector<float> vecColor = ParseColors(stFile.GetString("color", ""));
				if (vecColor.size() >= 3)
				{
					for (int i = 0; i < 3; i++)
						stStatus.afHazeColor_[i] = vecColor[i];
				}
				stStatus.fHazeStart_ = stFile.GetFloat("start", stStatus.fHazeStart_);
				stStatus.fHazeEnd_ = stFile.GetFloat("end", stStatus.fHazeEnd_);
				stStatus.fHazeBottom_ = stFile.GetFloat("bottom", stStatus.fHazeBottom_);
				stStatus.fHazeTop_ = stFile.GetFloat("top", stStatus.fHazeTop_);
				stFile.Leave();
			}

			/* 特効。*/
			if (stFile.Enter(sEffectsNodeName_))
			{
				stStatus.bIsEffectEnabled_ = stFile.GetBool("enabled", stStatus.bIsEffectEnabled_);
				stStatus.fEffectIntensity_ = stFile.GetFloat("intensity", stStatus.fEffectIntensity_);
				stStatus.bIsAutoEffectKept_ = stFile.GetBool("keepAuto", stStatus.bIsAutoEffectKept_);
				/* 書かれていれば(空の配列でも)丸ごと置き換える。空なら自動の演出に任せる。*/
				if (stFile.HasArray(sCuesNodeName_))
					stStatus.vecEffects_.clear();
				const int iEffectCount = stFile.GetArraySize(sCuesNodeName_);
				for (int i = 0; i < iEffectCount; i++)
				{
					LiveEffectCue stEffect;
					if (!stFile.EnterArrayElement(sCuesNodeName_, i))
						continue;

					ReadEffect(stFile, stEffect);
					stFile.Leave();
					stStatus.vecEffects_.push_back(stEffect);
				}
				stFile.Leave();
			}

			/* 客席のペンライト。*/
			if (stFile.Enter(sAudienceNodeName_))
			{
				stStatus.iAudienceCount_ = (std::max)(0, stFile.GetInt("count", stStatus.iAudienceCount_));
				stStatus.fAudienceY_ = stFile.GetFloat("y", stStatus.fAudienceY_);
				if (stFile.GetFloatArray("area", stStatus.afAudienceArea_, 4))
					stStatus.bHasAudienceArea_ = true;
				stStatus.fAudienceRise_ = stFile.GetFloat("rise", stStatus.fAudienceRise_);
				stStatus.fAudienceIntensity_ = (std::max)(0.0f, stFile.GetFloat("intensity", stStatus.fAudienceIntensity_));
				const std::vector<float> vecColor = ParseColors(stFile.GetString("colors", ""));
				if (!vecColor.empty())
					stStatus.vecAudienceColors_ = vecColor;

				/* 途中で色を変えるきっかけ。書かれていれば(空の配列でも)丸ごと置き換える。*/
				if (stFile.HasArray(sAudienceSwitchesNodeName_))
				{
					stStatus.vecAudienceSwitches_.clear();
					const int iSwitchCount = stFile.GetArraySize(sAudienceSwitchesNodeName_);
					for (int i = 0; i < iSwitchCount; i++)
					{
						if (!stFile.EnterArrayElement(sAudienceSwitchesNodeName_, i))
							continue;

						LiveAudienceSwitch stSwitch;
						stSwitch.fTime_ = stFile.GetFloat("time", stSwitch.fTime_);
						stSwitch.vecColors_ = ParseColors(stFile.GetString("colors", ""));
						stSwitch.fSpread_ = (std::max)(0.0f, stFile.GetFloat("spread", stSwitch.fSpread_));
						stSwitch.fIntensity_ = (std::max)(0.0f, stFile.GetFloat("intensity", stSwitch.fIntensity_));
						stFile.Leave();
						if (!stSwitch.vecColors_.empty())
							stStatus.vecAudienceSwitches_.push_back(stSwitch);
					}
					std::stable_sort(stStatus.vecAudienceSwitches_.begin(), stStatus.vecAudienceSwitches_.end(),
						[](const LiveAudienceSwitch& a, const LiveAudienceSwitch& b) { return a.fTime_ < b.fTime_; });
				}
				stFile.Leave();
			}

			/* ステージのモデルの材質の色。書かれていれば(空の配列でも)丸ごと置き換える。*/
			if (stFile.HasArray(sStageTintsNodeName_))
			{
				stStatus.vecStageTints_.clear();
				const int iTintCount = stFile.GetArraySize(sStageTintsNodeName_);
				for (int i = 0; i < iTintCount; i++)
				{
					if (!stFile.EnterArrayElement(sStageTintsNodeName_, i))
						continue;

					LiveStageTintCue stTint;
					stTint.fTime_ = stFile.GetFloat("time", stTint.fTime_);
					stFile.GetStringList("materials", stTint.vecMaterials_);
					const std::vector<float> vecColor = ParseColors(stFile.GetString("color", "#ffffff"));
					if (vecColor.size() >= 3)
					{
						stTint.afColor_[0] = vecColor[0];
						stTint.afColor_[1] = vecColor[1];
						stTint.afColor_[2] = vecColor[2];
					}
					stTint.fIntensity_ = (std::max)(0.0f, stFile.GetFloat("intensity", stTint.fIntensity_));
					stTint.fFade_ = (std::max)(0.0f, stFile.GetFloat("fade", stTint.fFade_));
					stTint.bIsLuminance_ = stFile.GetBool("luminance", stTint.bIsLuminance_);
					stFile.Leave();
					if (!stTint.vecMaterials_.empty())
						stStatus.vecStageTints_.push_back(stTint);
				}
				std::stable_sort(stStatus.vecStageTints_.begin(), stStatus.vecStageTints_.end(),
					[](const LiveStageTintCue& a, const LiveStageTintCue& b) { return a.fTime_ < b.fTime_; });
			}

			/* ステージのモデルの画面に流す映像。書かれていれば(空の配列でも)丸ごと置き換える。*/
			if (stFile.HasArray(sStageScreensNodeName_))
			{
				stStatus.vecStageScreens_.clear();
				const int iScreenCount = stFile.GetArraySize(sStageScreensNodeName_);
				for (int i = 0; i < iScreenCount; i++)
				{
					if (!stFile.EnterArrayElement(sStageScreensNodeName_, i))
						continue;

					LiveStageScreenCue stScreen;
					stScreen.fTime_ = stFile.GetFloat("time", stScreen.fTime_);
					stFile.GetStringList("materials", stScreen.vecMaterials_);
					const std::string sPattern = stFile.GetString("pattern", sScreenPatternNameList_[0]);
					for (int k = 0; k < static_cast<int>(sizeof(sScreenPatternNameList_) / sizeof(sScreenPatternNameList_[0])); k++)
					{
						if (sPattern == sScreenPatternNameList_[k])
							stScreen.fPattern_ = static_cast<float>(k);
					}
					stScreen.vecColors_ = ParseColors(stFile.GetString("colors", "#ffffff"));
					stScreen.fSpeed_ = stFile.GetFloat("speed", stScreen.fSpeed_);
					stScreen.fScale_ = (std::max)(0.01f, stFile.GetFloat("scale", stScreen.fScale_));
					stFile.GetFloatArray("center", stScreen.afCenter_, 3);
					stFile.GetFloatArray("uvCenter", stScreen.afUvCenter_, 2);
					stFile.Leave();
					if (!stScreen.vecMaterials_.empty())
						stStatus.vecStageScreens_.push_back(stScreen);
				}
				std::stable_sort(stStatus.vecStageScreens_.begin(), stStatus.vecStageScreens_.end(),
					[](const LiveStageScreenCue& a, const LiveStageScreenCue& b) { return a.fTime_ < b.fTime_; });
			}

			/* 灯体。書かれていれば既定の灯体を丸ごと置き換える。*/
			const int iRigCount = stFile.GetArraySize(sRigsNodeName_);
			if (iRigCount > 0)
			{
				stStatus.vecRigs_.clear();
				for (int i = 0; i < iRigCount; i++)
				{
					LiveLightRig stRig;
					if (!stFile.EnterArrayElement(sRigsNodeName_, i))
						continue;

					ReadRig(stFile, stRig);
					stFile.Leave();
					stStatus.vecRigs_.push_back(stRig);
				}
			}

			/* きっかけ。書かれていれば(空の配列でも)丸ごと置き換える。空なら bpm からの自動の演出になる。*/
			if (stFile.HasArray(sCuesNodeName_))
				stStatus.vecCues_.clear();
			const int iCueCount = stFile.GetArraySize(sCuesNodeName_);
			for (int i = 0; i < iCueCount; i++)
			{
				LiveLightCue stCue;
				if (!stFile.EnterArrayElement(sCuesNodeName_, i))
					continue;

				ReadCue(stFile, stCue);
				stFile.Leave();
				stStatus.vecCues_.push_back(stCue);
			}
		}
	}
}
