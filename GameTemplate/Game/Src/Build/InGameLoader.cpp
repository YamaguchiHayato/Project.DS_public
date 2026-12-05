#include "stdafx.h"
#include "InGameLoader.h"
#include <algorithm>
#include <chrono>
#include "Src/System/JobSystem/JobQueue.h"
#include "Src/System/LoadingLog.h"
#include "Src/Actor/Character/Common/CharacterAnimBank.h"
#include "Src/Actor/Stage/Stage.h"
#include "Src/Actor/Character/Player/Player.h"
#include "Src/UI/InGame/InGameUIManager.h"

namespace
{
	/**
	 * @brief  計測開始時刻からの経過ミリ秒を返す。LoadingLog の出力用。
	 * @param  begin 計測開始時刻。
	 * @return 経過時間（ミリ秒）。
	 */
	long long ElapsedMs(const std::chrono::steady_clock::time_point& begin)
	{
		return std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::steady_clock::now() - begin).count();
	}

	/*--------------------------------------------------------------------------*/
	/* ステージ必須tkm（BindStep開始前にバンクへ揃える）                        */
	/*--------------------------------------------------------------------------*/
	const char* STAGE_TKM = "Assets/modelData/stage/FirstStage/firstStage.tkm";						//! ステージ見た目モデル。
	const char* STAGE_COLLISION_TKM = "Assets/modelData/stage/FirstStage/firstStageCollision.tkm";	//! 壁などの静的コリジョン用モデル。
	const char* STAGE_GROUND_TKM = "Assets/modelData/stage/FirstStage/Ground.tkm";					//! 地面モデル。

	/*--------------------------------------------------------------------------*/
	/* プレイヤー（BindModelsを積む判定に使う最小セット）                       */
	/*--------------------------------------------------------------------------*/
	const char* PLAYER_TKM = "Assets/modelData/player/player.tkm";			//! プレイヤー体モデル。
	const char* PLAYER_IDLE_TKA = "Assets/animData/player/Idle.tka";		//! Bind開始判定用の代表アニメ。揃えば他アニメも続いている想定。

	/*--------------------------------------------------------------------------*/
	/* 先行読み込みアセット                                                     */
	/*--------------------------------------------------------------------------*/
	const char* M4A1_TKM = "Assets/modelData/gun/mainWeapon/M4A1.tkm";						//! メイン武器モデル。
	const char* M1911_TKM = "Assets/modelData/gun/subWeapon/m1911.tkm";						//! サブ武器モデル。
	const char* VOLUME_POINT_LIGHT_TKM = "Assets/modelData/preset/VolumePointLight.tkm";	//! ボリュームポイントライト用。
	const char* ZOMBIE_TKM = "Assets/modelData/zombie/zombie.tkm";							//! 雑魚ゾンビ。
	const char* BOMBER_TKM = "Assets/modelData/zombie/bomber/bomber.tkm";					//! 自爆ゾンビ。
	const char* BITE_TKM = "Assets/modelData/zombie/Bite/Bite.tkm";							//! バイトゾンビ。
	const char* PICKUP_SPAWN_TSV = "Assets/data/pickupSpawn_stage1.tsv";					//! ステージ1の物資配置テーブル。
	const char* TKA_EXT = ".tka";															//! アニメファイル拡張子。
	const bool TKM_LOAD_OPTIMIZE = false;													//! TkmFile::Load のメッシュ最適化フラグ（生データをそのまま読む）。

	/*--------------------------------------------------------------------------*/
	/* GO生成（InGame側のFindGO名と必ず揃える）                                 */
	/*--------------------------------------------------------------------------*/
	const int GO_PRIORITY_DEFAULT = 0;										//! NewGOの優先度。Loading中生成も通常優先。
	const int ACTIVE_JOB_EMPTY = 0;											//! 残存ジョブが空であることを示す閾値。
	const char* GO_NAME_STAGE = "stage";									//! StageのGO名。
	const char* GO_NAME_PLAYER = "player";									//! PlayerのGO名。

	/*--------------------------------------------------------------------------*/
	/* WorldPrep（InGame::Startの重い処理をLoadingへ前倒し）                    */
	/*--------------------------------------------------------------------------*/
	const int WORLD_PREP_STEP_INITIAL = 0;									//! WorldPrep 開始時の初期ステップ番号。
	const int WORLD_PREP_STEP_COUNT = 3;									//! Effect / UI / Pickupの総ステップ数。
	const int WORLD_PREP_STEP_EFFECT = 0;									//! EffectList素材登録。
	const int WORLD_PREP_STEP_UI = 1;										//! InGameUIManager生成。
	const int WORLD_PREP_STEP_PICKUP = 2;									//! 物資配置。

	/*--------------------------------------------------------------------------*/
	/* GetProgressの重み（合計0.99未満。完了時だけ1.0にしてバーの先走りを防ぐ） */
	/*--------------------------------------------------------------------------*/
	const float PROGRESS_NONE = 0.0f;										//! 未開始時の進捗。
	const float PROGRESS_DONE = 1.0f;										//! 全工程完了時の進捗。
	const float PROGRESS_FILE_WEIGHT = 0.55f;								//! ファイル読み込み帯（0〜55%）。
	const float PROGRESS_STAGE_WEIGHT = 0.20f;								//! Stage BindStep帯（〜75%）。
	const float PROGRESS_PLAYER_WEIGHT = 0.10f;								//! Player BindModels帯（〜85%）。
	const float PROGRESS_WORLD_WEIGHT = 0.14f;								//! WorldPrep帯（〜99%）。
	const float PROGRESS_CAP_BEFORE_DONE = 0.99f;							//! IsEssetialDone前の表示上限。
	const int PROGRESS_FILE_COUNT_MIN = 1;									//! ゼロ除算防止用の最低ファイル数。
}


namespace nsApp
{
	namespace nsSystem
	{
		namespace nsLoading
		{
			InGameLoader& InGameLoader::GetAsset()
			{
				static InGameLoader instance;
				return instance;
			}


			void InGameLoader::Start()
			{
				if (isStarted_)
					return;
				isStarted_ = true;

				nsSystem::nsLog::LoadingLog::Push("InGameLoader start");

				/* 優先0: プレイヤーと初期武器。最初に触る可能性が高い。*/
				EnqueueCharacter(CharacterModelType::Survivor, PLAYER_TKM);
				EnqueueModel(M4A1_TKM);
				EnqueueModel(M1911_TKM);
				EnqueueModel(VOLUME_POINT_LIGHT_TKM);

				/* 優先1: 敵。湧き開始前にバンクへ入れておく。*/
				EnqueueCharacter(CharacterModelType::Common, ZOMBIE_TKM);
				EnqueueCharacter(CharacterModelType::Bomber, BOMBER_TKM);
				EnqueueCharacter(CharacterModelType::Bite, BITE_TKM);

				/* 優先2: ステージ。BindStepに必要なtkm。*/
				EnqueueModel(STAGE_TKM);
				EnqueueModel(STAGE_COLLISION_TKM);
				EnqueueModel(STAGE_GROUND_TKM);
			}


			void InGameLoader::Update()
			{
				if (!isStarted_)
					return;

				TryEnqueueStageBuild();
				TryEnqueuePlayerBind();
				TryEnqueueWorldPrep();
			}


			bool InGameLoader::IsEssetialDone() const
			{
				if (!isStarted_)
					return false;

				if (nsJob::JobQueue::GetInstance().GetActiveJobCount() > ACTIVE_JOB_EMPTY)
					return false;

				if (pStage_ == nullptr || !pStage_->IsBinded())
					return false;

				if (pPlayer_ == nullptr || !pPlayer_->IsModelsBound())
					return false;

				if (!isWorldPrepDone_)
					return false;

				return true;
			}


			void InGameLoader::ResetProgress()
			{
				requested_.clear();
				pStage_ = nullptr;
				pPlayer_ = nullptr;
				isStarted_ = false;
				isStageBuildEnqueued_ = false;
				isPlayerBindEnqueued_ = false;
				worldPrepStep_ = WORLD_PREP_STEP_INITIAL;
				isWorldPrepEnqueued_ = false;
				isPickupsSpawned_ = false;
				isWorldPrepDone_ = false;
			}


			void InGameLoader::EnqueueModel(const char* path)
			{
				/* Workerでファイル読み込み、Mainでバンク登録。二重積みは無視する。*/
				if (g_k2EngineLow->GetTkmFileFromBank(path) != nullptr || !requested_.insert(path).second)
					return;

				const std::string filePath = path;
				nsJob::JobQueue::GetInstance().EnqueueWorker([filePath]()
					{
						const auto begin = std::chrono::steady_clock::now();
						TkmFile* tkm = new TkmFile();
						const bool isSucceeded = tkm->Load(filePath.c_str(), TKM_LOAD_OPTIMIZE);
						nsSystem::nsLog::LoadingLog::Push("read " + filePath + " " + std::to_string(ElapsedMs(begin)) + "ms");

						nsJob::JobQueue::GetInstance().EnqueueMain([filePath, tkm, isSucceeded]()
							{
								if (isSucceeded && g_k2EngineLow->GetTkmFileFromBank(filePath.c_str()) == nullptr)
									g_k2EngineLow->RegistTkmFileToBank(filePath.c_str(), tkm);
								else
									delete tkm;

								nsSystem::nsLog::LoadingLog::Push("regist " + filePath + (isSucceeded ? "" : " (failed)"));
							});
					});
			}


			void InGameLoader::EnqueueAnimation(const std::string& path)
			{
				if (g_k2EngineLow->GetTkaFileFromBank(path.c_str()) != nullptr || !requested_.insert(path).second)
					return;

				/* WorkerはファイルI/Oのみ。GPUやバンク操作はMainへ回す。*/
				nsJob::JobQueue::GetInstance().EnqueueWorker([path]()
					{
						const auto begin = std::chrono::steady_clock::now();
						TkaFile* tka = new TkaFile();
						tka->Load(path.c_str());
						nsSystem::nsLog::LoadingLog::Push("read " + path + " " + std::to_string(ElapsedMs(begin)) + "ms");

						nsJob::JobQueue::GetInstance().EnqueueMain([path, tka]()
							{
								if (g_k2EngineLow->GetTkaFileFromBank(path.c_str()) == nullptr)
									g_k2EngineLow->RegistTkaFileToBank(path.c_str(), tka);
								else
									delete tka;

								nsSystem::nsLog::LoadingLog::Push("regist " + path);
							});
					});
			}


			void InGameLoader::EnqueueCharacter(CharacterModelType type, const char* modelPath)
			{
				EnqueueModel(modelPath);

				const CharacterAnimBank* bank = FindCharacterAnimBank(type);
				if (bank == nullptr || bank->pEntries == nullptr)
					return;

				for (int i = 0; i < bank->iEntryCount; ++i)
					EnqueueAnimation(std::string(bank->pBasePath) + bank->pEntries[i].pFileStem + TKA_EXT);
			}


			void InGameLoader::TryEnqueueStageBuild()
			{
				if (pStage_ != nullptr && pStage_->IsBinded())
					return;

				if (g_k2EngineLow->GetTkmFileFromBank(STAGE_TKM) == nullptr)
					return;
				if (g_k2EngineLow->GetTkmFileFromBank(STAGE_COLLISION_TKM) == nullptr)
					return;
				if (g_k2EngineLow->GetTkmFileFromBank(STAGE_GROUND_TKM) == nullptr)
					return;

				/* いま1ステップ分をMainに積んでいる最中なら、次フレームのUpdateで続きを積む。*/
				if (isStageBuildEnqueued_)
					return;

				isStageBuildEnqueued_ = true;
				nsJob::JobQueue::GetInstance().EnqueueMain([this]()
					{
						if (pStage_ == nullptr)
							pStage_ = NewGO<nsActor::Stage>(GO_PRIORITY_DEFAULT, GO_NAME_STAGE);

						const auto begin = std::chrono::steady_clock::now();
						const bool done = pStage_->BindStep();
						nsSystem::nsLog::LoadingLog::Push(
							std::string("stage BindStep") + (done ? " done " : " ") + std::to_string(ElapsedMs(begin)) + "ms");

						/* フラグを戻し、未完了なら次のUpdateで次のBindStepを積めるようにする。*/
						isStageBuildEnqueued_ = false;
					});
			}


			void InGameLoader::TryEnqueuePlayerBind()
			{
				if (isPlayerBindEnqueued_)
					return;

				if (g_k2EngineLow->GetTkmFileFromBank(PLAYER_TKM) == nullptr)
					return;
				if (g_k2EngineLow->GetTkaFileFromBank(PLAYER_IDLE_TKA) == nullptr)
					return;

				isPlayerBindEnqueued_ = true;
				nsJob::JobQueue::GetInstance().EnqueueMain([this]()
					{
						if (pPlayer_ == nullptr)
							pPlayer_ = NewGO<nsActor::Player>(GO_PRIORITY_DEFAULT, GO_NAME_PLAYER);

						const auto begin = std::chrono::steady_clock::now();
						pPlayer_->BindModels();
						nsSystem::nsLog::LoadingLog::Push("player BindModels " + std::to_string(ElapsedMs(begin)) + "ms");
					});
			}


			void InGameLoader::ExecuteWorldPrepStep(int step)
			{
				const auto begin = std::chrono::steady_clock::now();

				/* ステップ番号に応じて重たい事前初期化を1工程ずつ消化する。*/
				if (step == WORLD_PREP_STEP_EFFECT)
				{
					prepEffects_.Init();
					nsSystem::nsLog::LoadingLog::Push("prep EffectList " + std::to_string(ElapsedMs(begin)) + "ms");
					return;
				}

				if (step == WORLD_PREP_STEP_UI)
				{
					nsUI::InGameUIManager::CreateInstance();
					nsSystem::nsLog::LoadingLog::Push("prep InGameUIManager " + std::to_string(ElapsedMs(begin)) + "ms");
					return;
				}

				if (step == WORLD_PREP_STEP_PICKUP)
				{
					prepPickupSpawner_.Spawn(PICKUP_SPAWN_TSV);
					isPickupsSpawned_ = true;
					nsSystem::nsLog::LoadingLog::Push("prep SpawnPickups " + std::to_string(ElapsedMs(begin)) + "ms");
				}
			}


			void InGameLoader::TryEnqueueWorldPrep()
			{
				if (isWorldPrepDone_ || isWorldPrepEnqueued_)
					return;

				if (pStage_ == nullptr || !pStage_->IsBinded())
					return;

				if (pPlayer_ == nullptr || !pPlayer_->IsModelsBound())
					return;

				if (nsJob::JobQueue::GetInstance().GetActiveJobCount() > ACTIVE_JOB_EMPTY)
					return;

				isWorldPrepEnqueued_ = true;
				const int step = worldPrepStep_;

				nsJob::JobQueue::GetInstance().EnqueueMain([this, step]()
					{
						ExecuteWorldPrepStep(step);

						++worldPrepStep_;
						isWorldPrepEnqueued_ = false;

						if (worldPrepStep_ >= WORLD_PREP_STEP_COUNT)
							isWorldPrepDone_ = true;
					});
			}


			float InGameLoader::CalcFileProgress() const
			{
				/* 残りジョブ数からファイル帯の完了率を概算する。*/
				const int totalFiles = (std::max)(PROGRESS_FILE_COUNT_MIN, static_cast<int>(requested_.size()));
				const int remainJobs = nsJob::JobQueue::GetInstance().GetActiveJobCount();
				const float remainRatio = static_cast<float>(remainJobs) / static_cast<float>(totalFiles);
				return PROGRESS_DONE - (std::max)(PROGRESS_NONE, (std::min)(PROGRESS_DONE, remainRatio));
			}


			float InGameLoader::GetProgress() const
			{
				if (!isStarted_)
					return PROGRESS_NONE;

				if (IsEssetialDone())
					return PROGRESS_DONE;

				float progress = CalcFileProgress() * PROGRESS_FILE_WEIGHT;

				/* BindStepの進み具合を細かく加算し、60%付近での長時間停止感を減らす。*/
				if (pStage_ != nullptr)
				{
					const float stageRatio = static_cast<float>(pStage_->GetBindStepIndex()) / static_cast<float>(nsActor::Stage::GetBindStepCount());
					progress += (std::min)(PROGRESS_DONE, stageRatio) * PROGRESS_STAGE_WEIGHT;
				}

				if (pPlayer_ != nullptr && pPlayer_->IsModelsBound())
					progress += PROGRESS_PLAYER_WEIGHT;

				progress += (static_cast<float>(worldPrepStep_) / static_cast<float>(WORLD_PREP_STEP_COUNT)) * PROGRESS_WORLD_WEIGHT;

				return (std::max)(PROGRESS_NONE, (std::min)(PROGRESS_CAP_BEFORE_DONE, progress));
			}
		}
	}
}