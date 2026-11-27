#include "stdafx.h"
#include "LiveDancerLineup.h"
#include <algorithm>
#include <chrono>
#include <execution>
#include <unordered_map>

namespace
{
	const float fMotionFramePerSecond_ = 30.0f;	//! PMXRender::SyncToMusicTime が秒をフレーム番号へ直すときの基準(MMD の 30fps)。
	const float fInitBudgetMs_ = 8.0f;			//! 1フレームで描画の初期化に使ってよい時間(ミリ秒)。
	const float fPumpBudgetMs_ = 6.0f;			//! 1フレームでテクスチャの転送と物理の初期化に使ってよい時間(ミリ秒)。
	const float fDefaultModelHeight_ = 20.0f;	//! 背丈を測れなかったときの背丈(MMD の単位)。

	/**
	 * @struct LoadedModel
	 * @brief 1つのファイルから読んだモデル。同じファイルを使う人へ写す元。
	 */
	struct LoadedModel
	{
		PMXModel stModel_;			//! 読んだモデル。
		float fHeight_ = 0.0f;		//! 頂点から測った背丈。
		bool bIsLoaded_ = false;	//! 読めたか。
	};

	/**
	 * @struct LoadedMotion
	 * @brief 1つのファイルから読んだ踊り。同じファイルを使う人へ写す元。
	 */
	struct LoadedMotion
	{
		VMDLoader stMotion_;		//! 読んだ踊り。
		bool bIsLoaded_ = false;	//! 読めたか。
	};

	/**
	 * @brief 頂点を走査して、モデルの背丈を測る。
	 * @param stModel 測るモデル。
	 * @return 背丈。頂点が取れなければ0。
	 */
	float MeasureModelHeight(const PMXModel& stModel)
	{
		if (stModel.vertices.empty())
			return 0.0f;

		float fMinY = stModel.vertices[0].pos[1];
		float fMaxY = fMinY;
		for (const PMXVertex& stVertex : stModel.vertices)
		{
			fMinY = (std::min)(fMinY, stVertex.pos[1]);
			fMaxY = (std::max)(fMaxY, stVertex.pos[1]);
		}

		return fMaxY - fMinY;
	}

	/**
	 * @brief 脚の長さ(「左足」と「左足首」のボーンの高さの差)を測る。
	 * @param stModel 測るモデル。
	 * @return 脚の長さ。ボーンが無ければ0。
	 */
	float MeasureLegLength(const PMXModel& stModel)
	{
		/* 「左足」「左足首」(UTF-8)。*/
		static const std::string sHipBoneName = "\xE5\xB7\xA6\xE8\xB6\xB3";
		static const std::string sAnkleBoneName = "\xE5\xB7\xA6\xE8\xB6\xB3\xE9\xA6\x96";
		float fHipY = 0.0f;
		float fAnkleY = 0.0f;
		bool bHasHip = false;
		bool bHasAnkle = false;
		for (const PMXBone& stBone : stModel.bones)
		{
			if (stBone.name == sHipBoneName) { fHipY = stBone.position.y; bHasHip = true; }
			if (stBone.name == sAnkleBoneName) { fAnkleY = stBone.position.y; bHasAnkle = true; }
		}

		return (bHasHip && bHasAnkle) ? (std::max)(0.0f, fHipY - fAnkleY) : 0.0f;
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

	/**
	 * @brief 自動の並びで、何番目の人が何列目の何番目に立つかを求める。
	 * @param iIndex     自動の並びの中での番号(0 がセンター)。
	 * @param iRowGrowth 1列下がるごとに増やす人数。
	 * @param iOutRow    列(0 がいちばん前)。
	 * @param iOutColumn 列の中での番号(左から)。
	 * @param iOutRowSize その列の人数。
	 * @details 前から 1人・1+増分・1+増分×2…と並べる。増分2なら 1・3・5・7…のピラミッドになる。
	 */
	void CalcFormationSlot(int iIndex, int iRowGrowth, int& iOutRow, int& iOutColumn, int& iOutRowSize)
	{
		iOutRow = 0;
		iOutRowSize = 1;
		while (iIndex >= iOutRowSize)
		{
			iIndex -= iOutRowSize;
			iOutRow++;
			iOutRowSize = 1 + iOutRow * iRowGrowth;
		}
		iOutColumn = iIndex;
	}

	/**
	 * @brief 始めてからのミリ秒を測る時計。
	 */
	class BudgetClock
	{
	public:
		/**
		 * @brief 測り始める。
		 */
		BudgetClock() : stStart_(std::chrono::steady_clock::now()) {}

		/**
		 * @brief 始めてからのミリ秒。
		 */
		float GetElapsedMs() const
		{
			return std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - stStart_).count();
		}

	private:
		std::chrono::steady_clock::time_point stStart_;	//! 測り始めた時刻。
	};
}


namespace nsApp
{
	namespace nsScene
	{
		LiveDancerLineup::~LiveDancerLineup()
		{
			/* 読み込みの途中で抜けたときは、裏のスレッドに次のファイルで止まってもらってから待つ。*/
			bIsCancel_ = true;
			if (stLoadThread_.joinable())
				stLoadThread_.join();

			/*
			 * ゲームを終えるときは、グラフィックス側が片付いてから各オブジェクトが壊される。
			 * そのときは描画エンジンがもう無いので触らない。
			 */
			if (g_renderingEngine == nullptr)
				return;

			/* 描画エンジンに残さない。*/
			for (const std::unique_ptr<Dancer>& pDancer : vecDancers_)
			{
				if (pDancer->bIsRegistered_)
					g_renderingEngine->RemovePMXObject(&pDancer->stRender_);
			}
		}


		void LiveDancerLineup::Begin(const nsData::WinningLiveStatus& stStatus)
		{
			/* 二度は始めない。*/
			if (enPhase_ != EnLoadPhase::None)
				return;

			BuildDancers(stStatus);

			/* ファイルの読み込みは重いので裏のスレッドで行う。その間もフレームは止めない。*/
			enPhase_ = EnLoadPhase::Disk;
			stLoadThread_ = std::thread([this]() { LoadFilesInBackground(); });
		}


		bool LiveDancerLineup::UpdateLoading()
		{
			switch (enPhase_)
			{
			case EnLoadPhase::Disk:
				/* 裏のスレッドが読み終えるまで待つ。読み終えたらスレッドを片付けて次へ。*/
				if (!bIsDiskLoaded_)
					return true;

				stLoadThread_.join();
				enPhase_ = EnLoadPhase::Init;
				return true;

			case EnLoadPhase::Init:
				/* 描画の初期化を、決めた時間の中で何人ぶんでも進める。*/
				if (InitDancers(fInitBudgetMs_))
					return true;

				enPhase_ = EnLoadPhase::Pump;
				return true;

			case EnLoadPhase::Pump:
				/* テクスチャの転送と物理の初期化を進める。*/
				if (PumpLoaders(fPumpBudgetMs_))
					return true;

				/* 全員そろったので、先読みしておいたテクスチャの残りを捨て、一斉に出す。*/
				PMXRender::ClearTextureBlobCache();
				ShowAll();
				enPhase_ = EnLoadPhase::Done;
				return false;

			default:
				/* 始めていないか、もう終わっている。*/
				return false;
			}
		}


		void LiveDancerLineup::SyncTime(float fSecond)
		{
			/* 各人の遅らせるぶんを引いて、踊りの頭から終わりの間に収めて合わせる。*/
			for (const std::unique_ptr<Dancer>& pDancer : vecDancers_)
			{
				if (!pDancer->bIsInited_ || !pDancer->bHasMotion_)
					continue;

				const float fMotionSecond = (std::max)(0.0f, (std::min)(fSecond - pDancer->fMotionDelay_, pDancer->fMotionEndSecond_));

				/*
				 * SyncToMusicTime は秒を 30fps のフレーム番号に直す作り。
				 * 60fps で作った VMD はフレーム番号が倍なので、そのぶん秒を伸ばして渡す。
				 */
				pDancer->stRender_.SyncToMusicTime(fMotionSecond * (pDancer->fMotionFps_ / fMotionFramePerSecond_));
			}
		}


		float LiveDancerLineup::GetEndSecond() const
		{
			/* 遅らせるぶんも含めて、いちばん遅く踊り終わる時刻。*/
			float fEndSecond = 0.0f;
			for (const std::unique_ptr<Dancer>& pDancer : vecDancers_)
			{
				if (pDancer->bIsInited_ && pDancer->bHasMotion_)
					fEndSecond = (std::max)(fEndSecond, pDancer->fMotionDelay_ + pDancer->fMotionEndSecond_);
			}

			return fEndSecond;
		}


		int LiveDancerLineup::GetReadyCount() const
		{
			/* 描画の初期化まで終えた人を数える。*/
			int iCount = 0;
			for (const std::unique_ptr<Dancer>& pDancer : vecDancers_)
			{
				if (pDancer->bIsInited_)
					iCount++;
			}

			return iCount;
		}


		void LiveDancerLineup::GetStageBounds(Vector3& vOutMin, Vector3& vOutMax) const
		{
			/* 出ている人の足もとの範囲と、いちばん高い背丈。誰も出ていなければ原点に1人ぶん。*/
			bool bIsFirst = true;
			vOutMin = Vector3::Zero;
			vOutMax = Vector3(0.0f, fDefaultModelHeight_, 0.0f);
			for (const std::unique_ptr<Dancer>& pDancer : vecDancers_)
			{
				if (!pDancer->bIsInited_)
					continue;

				const DirectX::XMFLOAT3& vPosition = pDancer->vPosition_;
				const float fHeight = (pDancer->fModelHeight_ > 0.0f) ? pDancer->fModelHeight_ : fDefaultModelHeight_;
				if (bIsFirst)
				{
					vOutMin = Vector3(vPosition.x, 0.0f, vPosition.z);
					vOutMax = Vector3(vPosition.x, fHeight, vPosition.z);
					bIsFirst = false;
					continue;
				}

				vOutMin.x = (std::min)(vOutMin.x, vPosition.x);
				vOutMin.z = (std::min)(vOutMin.z, vPosition.z);
				vOutMax.x = (std::max)(vOutMax.x, vPosition.x);
				vOutMax.y = (std::max)(vOutMax.y, fHeight);
				vOutMax.z = (std::max)(vOutMax.z, vPosition.z);
			}
		}


		float LiveDancerLineup::CalcFitDistance(float fCenterX, float fSideMargin, float fHalfViewAngleX) const
		{
			/* いちばん前の列の奥行き。距離はここから測る。*/
			Vector3 vMin;
			Vector3 vMax;
			GetStageBounds(vMin, vMax);

			/*
			 * 人ごとに「その人が画面の端に収まる距離」を求め、いちばん遠いものを取る。
			 * その人までの距離は (前の列からの距離 + その人の奥行き) なので、奥にいる人ほど近づいてよい。
			 */
			const float fTan = tanf(fHalfViewAngleX);
			float fDistance = 0.0f;
			for (const std::unique_ptr<Dancer>& pDancer : vecDancers_)
			{
				if (!pDancer->bIsInited_)
					continue;

				const float fSide = fabsf(pDancer->vPosition_.x - fCenterX) + fSideMargin;
				const float fBehind = pDancer->vPosition_.z - vMin.z;
				fDistance = (std::max)(fDistance, fSide / fTan - fBehind);
			}

			return fDistance;
		}


		void LiveDancerLineup::SetSceneLighting(bool bIsEnabled, float fBoost)
		{
			for (const std::unique_ptr<Dancer>& pDancer : vecDancers_)
			{
				if (pDancer->bIsInited_)
					pDancer->stRender_.SetSceneLighting(bIsEnabled, fBoost);
			}
		}


		void LiveDancerLineup::SetRimLook(float fStrength, const Vector3& vColor, float fPower)
		{
			for (const std::unique_ptr<Dancer>& pDancer : vecDancers_)
			{
				pDancer->stRender_.SetRimStrength(fStrength);
				pDancer->stRender_.SetRimLook(DirectX::XMFLOAT3(vColor.x, vColor.y, vColor.z), fPower);
			}
		}


		void LiveDancerLineup::GetLeadPositions(int iMax, std::vector<Vector3>& vecOutPositions)
		{
			/* 「センター」(UTF-8)。MMD のモデルで腰のあたりにある、体全体を動かすボーン。*/
			static const std::string sCenterBoneName = "\xE3\x82\xBB\xE3\x83\xB3\xE3\x82\xBF\xE3\x83\xBC";
			static const float fChestRate = 0.6f;	//! 胸の高さ(背丈に対する割合)。
			static const float fCenterRate = 0.45f;	//! 「センター」ボーンのおよその高さ(背丈に対する割合)。

			vecOutPositions.clear();
			for (const std::unique_ptr<Dancer>& pDancer : vecDancers_)
			{
				if (static_cast<int>(vecOutPositions.size()) >= iMax)
					break;

				if (!pDancer->bIsRegistered_)
					continue;

				/* ボーンが取れれば、踊りで動いた位置。取れなければ立つ位置。*/
				if (pDancer->iCenterBone_ == -2)
					pDancer->iCenterBone_ = pDancer->stRender_.FindBoneIndex(sCenterBoneName);

				DirectX::XMFLOAT3 vBone;
				if (pDancer->iCenterBone_ >= 0 && pDancer->stRender_.GetBoneWorldPosition(pDancer->iCenterBone_, vBone))
				{
					vecOutPositions.emplace_back(vBone.x, vBone.y + pDancer->fModelHeight_ * (fChestRate - fCenterRate), vBone.z);
					continue;
				}

				vecOutPositions.emplace_back(pDancer->vPosition_.x, pDancer->vPosition_.y + pDancer->fModelHeight_ * fChestRate, pDancer->vPosition_.z);
			}
		}


		void LiveDancerLineup::BuildDancers(const nsData::WinningLiveStatus& stStatus)
		{
			sDefaultModelPath_ = stStatus.sDefaultModelPath_;
			sDefaultMotionPath_ = stStatus.sDefaultMotionPath_;
			fDefaultMotionFps_ = stStatus.fDefaultMotionFps_;

			const int iCount = (std::max)(1, (std::min)(stStatus.iDancerCount_, nsData::WinningLiveTable::iMaxDancerCount_));
			int iAutoIndex = 0;
			vecDancers_.clear();
			vecDancers_.reserve(iCount);
			for (int i = 0; i < iCount; i++)
			{
				std::unique_ptr<Dancer> pDancer = std::make_unique<Dancer>();

				/* 書かれていない人と項目は、全員共通の既定値で埋める。*/
				const nsData::LiveDancerStatus stWritten = (i < static_cast<int>(stStatus.vecDancers_.size())) ? stStatus.vecDancers_[i] : nsData::LiveDancerStatus();
				pDancer->sModelPath_ = stWritten.sModelPath_.empty() ? sDefaultModelPath_ : stWritten.sModelPath_;
				pDancer->sMotionPath_ = stWritten.sMotionPath_.empty() ? sDefaultMotionPath_ : stWritten.sMotionPath_;
				pDancer->fMotionFps_ = (stWritten.fMotionFps_ > 0.0f) ? stWritten.fMotionFps_ : fDefaultMotionFps_;
				pDancer->fTurnDegree_ = stWritten.fTurnDegree_;
				pDancer->fMotionDelay_ = stWritten.fMotionDelay_;
				pDancer->vecFaceMotionPaths_ = stWritten.vecFaceMotionPaths_;
				pDancer->fFaceMotionFrame_ = stWritten.fFaceMotionFrame_;
				pDancer->bIsIkEnabled_ = stWritten.bHasIk_ ? stWritten.bIsIkEnabled_ : stStatus.bIsDefaultIkEnabled_;
				pDancer->bUseArmRestCorrection_ = stWritten.bHasMotionArmAngle_ || stStatus.bHasDefaultMotionArmAngle_;
				pDancer->fMotionArmAngle_ = stWritten.bHasMotionArmAngle_ ? stWritten.fMotionArmAngle_ : stStatus.fDefaultMotionArmAngle_;
				if (stWritten.bHasMotionLegLength_)
					pDancer->fMotionLegLength_ = stWritten.fMotionLegLength_;
				else if (stStatus.bHasDefaultMotionLegLength_)
					pDancer->fMotionLegLength_ = stStatus.fDefaultMotionLegLength_;

				/* 位置が書かれていなければ、自動の並び(前から1人・3人・5人…)の空いている所に立たせる。*/
				if (stWritten.bHasPosition_)
				{
					pDancer->vPosition_ = { stWritten.afPosition_[0], stWritten.afPosition_[1], stWritten.afPosition_[2] };
				}
				else
				{
					int iRow = 0;
					int iColumn = 0;
					int iRowSize = 1;
					CalcFormationSlot(iAutoIndex, stStatus.iRowGrowth_, iRow, iColumn, iRowSize);
					pDancer->vPosition_ = { (static_cast<float>(iColumn) - static_cast<float>(iRowSize - 1) * 0.5f) * stStatus.fSpacingX_, 0.0f, static_cast<float>(iRow) * stStatus.fSpacingZ_ };
					pDancer->fMotionDelay_ += static_cast<float>(iRow) * stStatus.fRowDelay_;
					iAutoIndex++;
				}

				/* 物理は前の何人かだけ。後ろの人は物理を作らないので軽い。*/
				pDancer->bUsePhysics_ = i < stStatus.iPhysicsCount_;
				vecDancers_.push_back(std::move(pDancer));
			}
		}


		void LiveDancerLineup::LoadFilesInBackground()
		{
			/*
			 * 使うファイルを重なり無しで集める。同じファイルは1回だけ読む(50人が同じモデルでも読み込みは1回)。
			 * 読めなかった人の代わりに使うので、既定のモデルと踊りも必ず入れておく。
			 */
			std::unordered_map<std::string, std::unique_ptr<LoadedModel>> mapModel;
			std::unordered_map<std::string, std::unique_ptr<LoadedMotion>> mapMotion;
			mapModel[sDefaultModelPath_] = std::make_unique<LoadedModel>();
			mapMotion[sDefaultMotionPath_] = std::make_unique<LoadedMotion>();
			for (const std::unique_ptr<Dancer>& pDancer : vecDancers_)
			{
				if (mapModel.count(pDancer->sModelPath_) == 0)
					mapModel[pDancer->sModelPath_] = std::make_unique<LoadedModel>();
				if (mapMotion.count(pDancer->sMotionPath_) == 0)
					mapMotion[pDancer->sMotionPath_] = std::make_unique<LoadedMotion>();
				for (const std::string& sFacePath : pDancer->vecFaceMotionPaths_)
				{
					if (!sFacePath.empty() && mapMotion.count(sFacePath) == 0)
						mapMotion[sFacePath] = std::make_unique<LoadedMotion>();
				}
			}

			/* 違うファイルどうしは並列に読む。モデルはテクスチャも先読みしておく(メインスレッドでは転送だけになる)。*/
			std::vector<std::pair<const std::string*, LoadedModel*>> vecModelJob;
			for (auto& stPair : mapModel)
				vecModelJob.emplace_back(&stPair.first, stPair.second.get());

			std::for_each(std::execution::par, vecModelJob.begin(), vecModelJob.end(), [this](const std::pair<const std::string*, LoadedModel*>& stJob)
				{
					if (bIsCancel_)
						return;

					PMXLoader stLoader;
					stLoader.LoadFromFile(*stJob.first, stJob.second->stModel_);
					stJob.second->bIsLoaded_ = !stJob.second->stModel_.vertices.empty() && !stJob.second->stModel_.indices.empty();
					if (!stJob.second->bIsLoaded_)
						return;

					stJob.second->fHeight_ = MeasureModelHeight(stJob.second->stModel_);
					PMXRender::PreloadTextureBlobs(stJob.second->stModel_);
				});

			std::vector<std::pair<const std::string*, LoadedMotion*>> vecMotionJob;
			for (auto& stPair : mapMotion)
				vecMotionJob.emplace_back(&stPair.first, stPair.second.get());

			std::for_each(std::execution::par, vecMotionJob.begin(), vecMotionJob.end(), [this](const std::pair<const std::string*, LoadedMotion*>& stJob)
				{
					if (bIsCancel_)
						return;

					stJob.second->bIsLoaded_ = stJob.second->stMotion_.Load(*stJob.first);
				});

			/* 各人へ写す。読めなかったファイルの人は、既定のモデル・踊りに差し替える。*/
			/* 並列に引くので、表は const で見る(書き換えない引き方だけを使う)。*/
			const auto& mapModelView = mapModel;
			const auto& mapMotionView = mapMotion;
			const LoadedModel* pDefaultModel = mapModelView.at(sDefaultModelPath_).get();
			const LoadedMotion* pDefaultMotion = mapMotionView.at(sDefaultMotionPath_).get();
			std::for_each(std::execution::par, vecDancers_.begin(), vecDancers_.end(), [&](const std::unique_ptr<Dancer>& pDancer)
				{
					if (bIsCancel_)
						return;

					const LoadedModel* pModel = mapModelView.at(pDancer->sModelPath_).get();
					if (!pModel->bIsLoaded_)
					{
						DebugPrint("[LiveDancerLineup] モデルを読めないので既定のモデルにする: %s\n", pDancer->sModelPath_.c_str());
						pModel = pDefaultModel;
					}
					if (pModel->bIsLoaded_)
					{
						pDancer->stModel_ = pModel->stModel_;
						pDancer->fModelHeight_ = pModel->fHeight_;
						pDancer->bHasModel_ = true;
					}

					const LoadedMotion* pMotion = mapMotionView.at(pDancer->sMotionPath_).get();
					if (!pMotion->bIsLoaded_)
					{
						DebugPrint("[LiveDancerLineup] 踊りを読めないので既定の踊りにする: %s\n", pDancer->sMotionPath_.c_str());
						pMotion = pDefaultMotion;
						pDancer->fMotionFps_ = fDefaultMotionFps_;
					}
					if (pMotion->bIsLoaded_)
					{
						pDancer->stMotion_ = pMotion->stMotion_;
						pDancer->bHasMotion_ = true;
					}

					/*
					 * 表情を重ねる(表情の VMD はモーフだけが入っている)。目と口のように分かれていれば順に重ねる。
					 * faceMotionFrame の分だけ後ろへずらす。読めなかったものは飛ばして踊りだけで出す。
					 */
					if (pDancer->bHasMotion_)
					{
						for (const std::string& sFacePath : pDancer->vecFaceMotionPaths_)
						{
							if (sFacePath.empty())
								continue;

							const LoadedMotion* pFace = mapMotionView.at(sFacePath).get();
							if (pFace->bIsLoaded_)
								pDancer->stMotion_.Merge(pFace->stMotion_, pDancer->fFaceMotionFrame_);
							else
								DebugPrint("[LiveDancerLineup] 表情を読めないので重ねない: %s\n", sFacePath.c_str());
						}
					}
				});

			bIsDiskLoaded_ = true;
		}


		bool LiveDancerLineup::InitDancers(float fBudgetMs)
		{
			/* 1人は必ず進める。そのあとは時間が残っている限り続ける。*/
			const BudgetClock stClock;
			RenderTarget& stMainRenderTarget = g_renderingEngine->GetMainRenderTarget();
			do
			{
				Dancer& stDancer = *vecDancers_[iInitIndex_];
				iInitIndex_++;
				if (!stDancer.bHasModel_)
					continue;

				/* 物理を使わない人は、初期化の前に止めておく(物理を作らないので読み込みも軽くなる)。*/
				stDancer.stRender_.SetPhysicsEnabled(stDancer.bUsePhysics_);
				if (!stDancer.stRender_.Init(stDancer.stModel_, stMainRenderTarget.GetColorBufferFormat(), stMainRenderTarget.GetDepthBufferFormat()))
				{
					DebugPrint("[LiveDancerLineup] 描画の初期化に失敗した: %s\n", stDancer.sModelPath_.c_str());
					continue;
				}

				/* 踊りを付ける。カメラは乗っ取らせない。踊りは残像で溶けて見えるのでブラーからも外す。*/
				if (stDancer.bHasMotion_)
				{
					stDancer.stRender_.AttachVMD(&stDancer.stMotion_);
					const float fEndFrame = stDancer.stRender_.GetVMDEndFrameDebug();
					stDancer.fMotionEndSecond_ = (fEndFrame > 0.0f) ? (fEndFrame / stDancer.fMotionFps_) : 0.0f;

					/* 踊りとモデルで腕の基準姿勢が違えば(T ポーズ用の踊りを A ポーズのモデルで、など)腕を合わせる。*/
					if (stDancer.bUseArmRestCorrection_)
						stDancer.stRender_.SetArmRestCorrection(stDancer.fMotionArmAngle_);

					/* 踊りを作ったモデルと脚の長さが違えば、センターの上下の動きを脚の長さの比で縮める(足が床に埋まらないように)。*/
					if (stDancer.fMotionLegLength_ > 0.0f)
					{
						const float fLegLength = MeasureLegLength(stDancer.stModel_);
						if (fLegLength > 0.0f)
							stDancer.stRender_.SetCenterHeightScale(fLegLength / stDancer.fMotionLegLength_);
					}
				}
				stDancer.stRender_.SetEnableCameraVMD(false);
				stDancer.stRender_.SetIKEnabled(stDancer.bIsIkEnabled_);
				stDancer.stRender_.SetMotionBlurEnable(false);
				stDancer.stRender_.SetAnimPlaySpeed(1.0f);
				stDancer.stRender_.SetRootTransform(stDancer.vPosition_, MakeTurnY(stDancer.fTurnDegree_));
				stDancer.bIsInited_ = true;
			} while (iInitIndex_ < static_cast<int>(vecDancers_.size()) && stClock.GetElapsedMs() < fBudgetMs);

			return iInitIndex_ < static_cast<int>(vecDancers_.size());
		}


		bool LiveDancerLineup::PumpLoaders(float fBudgetMs)
		{
			/*
			 * 全員を順番に1歩ずつ進め、時間が残っている限り何周でも回す。
			 * 重い1歩(大きいテクスチャ・物理の初期化)が来たら、そこで自然に打ち切られる。
			 */
			const BudgetClock stClock;
			bool bIsPhysicsDone = false;
			bool bIsLoading = true;
			while (bIsLoading && stClock.GetElapsedMs() < fBudgetMs)
			{
				bIsLoading = false;
				bool bIsProgressed = false;
				for (const std::unique_ptr<Dancer>& pDancer : vecDancers_)
				{
					PMXRender& stRender = pDancer->stRender_;
					if (!pDancer->bIsInited_ || !stRender.IsLoading())
						continue;

					bIsLoading = true;
					if (stClock.GetElapsedMs() >= fBudgetMs)
						break;

					/* 物理の初期化(剛体を作る)は重いので、1フレーム1人まで。*/
					if (stRender.IsPendingPhysicsInit())
					{
						if (bIsPhysicsDone)
							continue;
						bIsPhysicsDone = true;
					}

					stRender.UpdateLoader();
					bIsProgressed = true;
				}

				/* 全員が物理の順番待ちで進めなかったら、このフレームはここまで。*/
				if (!bIsProgressed)
					break;
			}

			return bIsLoading;
		}


		void LiveDancerLineup::ShowAll()
		{
			/*
			 * 描画エンジンは、物理を落ち着かせている間(12フレームほど)は姿勢を求めずに描くので、
			 * 何もしないと出た直後に素体の T ポーズが見える。
			 * 物理を止めて一度だけ姿勢を求めておけば、落ち着かせている間もその姿勢で描かれる。
			 * 人数が多いので並列に求める(描画エンジンも毎フレーム同じように並列で求めている)。
			 */
			std::for_each(std::execution::par, vecDancers_.begin(), vecDancers_.end(), [](const std::unique_ptr<Dancer>& pDancer)
				{
					if (!pDancer->bIsInited_)
						return;

					PMXRender& stRender = pDancer->stRender_;
					stRender.SetPhysicsEnabled(false);
					stRender.SyncToMusicTime(0.0f);
					stRender.UpdateAnimation();
					stRender.SetPhysicsEnabled(pDancer->bUsePhysics_);
					if (pDancer->bUsePhysics_)
						stRender.ResetPhysics();
				});

			/* 一斉に出す。*/
			for (const std::unique_ptr<Dancer>& pDancer : vecDancers_)
			{
				if (!pDancer->bIsInited_ || pDancer->bIsRegistered_)
					continue;

				g_renderingEngine->AddPMXObject(&pDancer->stRender_);
				pDancer->bIsRegistered_ = true;
			}
		}
	}
}
