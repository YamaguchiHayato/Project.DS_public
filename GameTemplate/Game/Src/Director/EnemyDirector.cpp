#include "stdafx.h"
#include "EnemyDirector.h"
#include "Src/Director/EnemySpawner.h"
#include "Src/Actor/Character/Player/Player.h"

namespace
{
	/* 射撃場と同じ配置表。ステージを増やすときはパスを切り替えるか、stage列付き表にする。*/
	const char* ENEMY_SPAWN_FILE_PATH = "Assets/data/enemySpawn_stage1.tsv";	//! 配置表 TSV のパス。
	constexpr int POOL_NEW_PER_FRAME = 2;									//! 1フレームあたりのプール NewGO 数。
	constexpr int SPAWNER_NEW_PER_FRAME = 2;								//! 1フレームあたりのスポナー生成数。
}


namespace nsApp
{
	namespace nsDirector
	{
		EnemyDirector::~EnemyDirector()
		{
			/* スポナーを先に消して、以降の湧きを止める。*/
			for (EnemySpawner* pSpawner : vecSpawners_)
			{
				if (pSpawner != nullptr)
					DeleteGO(pSpawner);
			}
			vecSpawners_.clear();
		}


		bool EnemyDirector::Start()
		{
			/*
			 * 重い Init / スポナー一括 NewGO はしない。
			 * Update で InitStep → スポナーを分散する。
			 */
			vecPendingSettings_.clear();
			nsK2EngineLow::nsSystem::nsTSVFile::TSVTableLoader::LoadList(ENEMY_SPAWN_FILE_PATH, vecPendingSettings_);
			iSpawnerBuildIndex_ = 0;
			bPoolReady_ = false;
			bSpawnersReady_ = false;
			return true;
		}


		void EnemyDirector::Update()
		{
			/* プール枠を少しずつ用意する。*/
			if (!bPoolReady_)
			{
				if (!enemyPool_.InitStep(POOL_NEW_PER_FRAME))
					return;
				bPoolReady_ = true;
			}

			/* スポナーも少しずつ立てる（20行超を1フレームで NewGO しない）。*/
			if (!bSpawnersReady_)
			{
				int iBuilt = 0;
				while (iSpawnerBuildIndex_ < static_cast<int>(vecPendingSettings_.size())
					&& iBuilt < SPAWNER_NEW_PER_FRAME)
				{
					/* 今回の設定行を取り出し、スポナーを生成して紐づける。*/
					const EnemySpawnSetting& stSetting = vecPendingSettings_[iSpawnerBuildIndex_];
					EnemySpawner* pSpawner = NewGO<EnemySpawner>(0, "enemySpawner");
					pSpawner->SetPool(&enemyPool_);
					pSpawner->SetTarget(pTarget_);
					pSpawner->SetSetting(stSetting);
					vecSpawners_.push_back(pSpawner);
					++iSpawnerBuildIndex_;
					++iBuilt;
				}

				if (iSpawnerBuildIndex_ >= static_cast<int>(vecPendingSettings_.size()))
				{
					vecPendingSettings_.clear();
					bSpawnersReady_ = true;
				}
			}
		}


		void EnemyDirector::SpawnFromTable()
		{
			/* Update 側の段階構築に任せる。互換のため空実装。*/
		}


		void EnemyDirector::SetTarget(nsActor::Player* pTarget)
		{
			/* 後から来た SetTarget でも全スポナーへ行き渡るように保持する。*/
			pTarget_ = pTarget;

			for (EnemySpawner* pSpawner : vecSpawners_)
			{
				if (pSpawner == nullptr)
					continue;
				pSpawner->SetTarget(pTarget_);
			}
		}
	}
}
