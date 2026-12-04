#include "stdafx.h"
#include "InGameLoader.h"
#include <chrono>
#include "Src/System/JobSystem/JobQueue.h"
#include "Src/System/LoadingLog.h"
#include "Src/Actor/Character/Common/CharacterAnimBank.h"
#include "Src/Actor/Stage/Stage.h"
#include "Src/Actor/Character/Player/Player.h"
#include "Src/UI/InGame/InGameUIManager.h"

namespace
{
	long long ElapsedMs(const std::chrono::steady_clock::time_point& begin)
	{
		return std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::steady_clock::now() - begin).count();
	}

	const char* STAGE_TKM = "Assets/modelData/stage/FirstStage/firstStage.tkm";
	const char* STAGE_COLLISION_TKM = "Assets/modelData/stage/FirstStage/firstStageCollision.tkm";
	const char* STAGE_GROUND_TKM = "Assets/modelData/stage/FirstStage/Ground.tkm";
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

				/* 優先0: プレイヤーと初期武器。*/
				EnqueueCharacter(CharacterModelType::Survivor, "Assets/modelData/player/player.tkm");
				EnqueueModel("Assets/modelData/gun/mainWeapon/M4A1.tkm");
				EnqueueModel("Assets/modelData/gun/subWeapon/m1911.tkm");
				EnqueueModel("Assets/modelData/preset/VolumePointLight.tkm");

				/* 優先1: ゾンビ。*/
				EnqueueCharacter(CharacterModelType::Common, "Assets/modelData/zombie/zombie.tkm");
				EnqueueCharacter(CharacterModelType::Bomber, "Assets/modelData/zombie/bomber/bomber.tkm");
				EnqueueCharacter(CharacterModelType::Bite, "Assets/modelData/zombie/Bite/Bite.tkm");

				/* 優先2: ステージ（Build に必要）。*/
				EnqueueModel(STAGE_TKM);
				EnqueueModel(STAGE_COLLISION_TKM);
				EnqueueModel(STAGE_GROUND_TKM);
			}


			void InGameLoader::Update()
			{
				/* ローディングを始めていないのなら何もしない。*/
				if (!isStarted_)
					return;

				/* T1/T2 の読み込みと、T0 のバンク登録が全部終わるまで待つ。*/
				TryEnqueueStageBuild();
				TryEnqueuePlayerBind();
				TryEnqueueWorldPrep();
			}


			bool InGameLoader::IsEssetialDone() const
			{
				/* ローディングを始めていないのなら完了としない。*/
				if (!isStarted_)
					return false;

				/* ワーカー／メインのジョブが残っていれば待つ。*/
				if (nsJob::JobQueue::GetInstance().GetActiveJobCount() > 0)
					return false;

				/* Stage の Bind まで終わっていること。*/
				if (pStage_ == nullptr || !pStage_->IsBinded())
					return false;

				/* Player の BindModels まで終わっていること。*/
				if (pPlayer_ == nullptr || !pPlayer_->IsModelsBound())
					return false;

				/* 世界準備（エフェクト・UI・物資）まで終わっていること。*/
				if (!isWorldPrepDone_)
					return false;

				return true;
			}


			void InGameLoader::ResetProgress()
			{
				/* Stage はシーン側が DeleteGO する。ポインタだけ外す。*/
				requested_.clear();
				pStage_ = nullptr;
				pPlayer_ = nullptr;
				isStarted_ = false;
				isStageBuildEnqueued_ = false;
				isPlayerBindEnqueued_ = false;
				worldPrepStep_ = 0;
				isWorldPrepEnqueued_ = false;
				isPickupsSpawned_ = false;
				isWorldPrepDone_ = false;
			}


			void InGameLoader::EnqueueModel(const char* path)
			{
				if (g_k2EngineLow->GetTkmFileFromBank(path) != nullptr || !requested_.insert(path).second)
					return;

				const std::string filePath = path;
				nsJob::JobQueue::GetInstance().EnqueueWorker([filePath]()
					{
						const auto begin = std::chrono::steady_clock::now();
						TkmFile* tkm = new TkmFile();
						const bool isSucceeded = tkm->Load(filePath.c_str(), false);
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
				/* 前回のプレイで登録済み、または今回すでに積んだなら読まない。*/
				if (g_k2EngineLow->GetTkaFileFromBank(path.c_str()) != nullptr || !requested_.insert(path).second)
					return;

				/* T1/T2: ファイルを読むだけ。GPU は触らない。*/
				nsJob::JobQueue::GetInstance().EnqueueWorker([path]()
					{
						/* T1/T2: ファイルを読むだけ。GPU は触らない。*/
						const auto begin = std::chrono::steady_clock::now();
						TkaFile* tka = new TkaFile();
						tka->Load(path.c_str());
						nsSystem::nsLog::LoadingLog::Push("read " + path + " " + std::to_string(ElapsedMs(begin)) + "ms");

						/* T0: バンク登録は PumpMain の中で行う。*/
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
					EnqueueAnimation(std::string(bank->pBasePath) + bank->pEntries[i].pFileStem + ".tka");
			}


			void InGameLoader::TryEnqueueStageBuild()
			{
				/* すでに積んでいれば何もしない。*/
				if (isStageBuildEnqueued_)
					return;

				/* ステージ用 tkm が揃うまで待つ。*/
				if (g_k2EngineLow->GetTkmFileFromBank(STAGE_TKM) == nullptr)
					return;
				if (g_k2EngineLow->GetTkmFileFromBank(STAGE_COLLISION_TKM) == nullptr)
					return;
				if (g_k2EngineLow->GetTkmFileFromBank(STAGE_GROUND_TKM) == nullptr)
					return;

				/* ステージの生成と Bind を積む。*/
				isStageBuildEnqueued_ = true;
				/* メインスレッドで NewGO と Bind をコールする。*/
				nsJob::JobQueue::GetInstance().EnqueueMain([this]()
				{
					/* NewGO と Bind はメインスレッドのみ。*/
					if (pStage_ == nullptr)
						pStage_ = NewGO<nsActor::Stage>(0, "stage");

					const auto begin = std::chrono::steady_clock::now();
					pStage_->Bind();
					nsSystem::nsLog::LoadingLog::Push("stage Bind " + std::to_string(ElapsedMs(begin)) + "ms");
				});
			}		


			void InGameLoader::TryEnqueuePlayerBind()
			{
				/* すでに積んでいれば何もしない。*/
				if (isPlayerBindEnqueued_)
					return;

				/* 体＋代表アニメがバンクにあれば十分。*/
				if (g_k2EngineLow->GetTkmFileFromBank("Assets/modelData/player/player.tkm") == nullptr)
					return;
				if (g_k2EngineLow->GetTkaFileFromBank("Assets/animData/player/Idle.tka") == nullptr) // 実際のパスに合わせる
					return;

				/* プレイヤーの生成と BindModels を積む。*/
				isPlayerBindEnqueued_ = true;
				nsJob::JobQueue::GetInstance().EnqueueMain([this]()
					{
						/* NewGO と BindModels はメインスレッドのみ。*/
						if (pPlayer_ == nullptr)
							pPlayer_ = NewGO<nsActor::Player>(0, "player");

						/* BindModels はメインスレッドで呼ぶ。*/
						const auto begin = std::chrono::steady_clock::now();
						pPlayer_->BindModels();
						nsSystem::nsLog::LoadingLog::Push("player BindModels " + std::to_string(ElapsedMs(begin)) + "ms");
					});
			}


			void InGameLoader::TryEnqueueWorldPrep()
			{
				/* すでに積んでいる、または完了済みなら何もしない。*/
				if (isWorldPrepDone_ || isWorldPrepEnqueued_)
					return;

				/* Stage と Player の Bind が終わるまで待つ。*/
				if (pStage_ == nullptr || !pStage_->IsBinded())
					return;

				/* Player の BindModels が終わるまで待つ。*/
				if (pPlayer_ == nullptr || !pPlayer_->IsModelsBound())
					return;

				/* メインスレッドのジョブが残っていれば待つ。*/
				if (nsJob::JobQueue::GetInstance().GetActiveJobCount() > 0)
					return;

				/* ここまで来たら、Effect / UI / Pickup の順で積む。*/
				isWorldPrepEnqueued_ = true;
				const int step = worldPrepStep_;

				/* メインスレッドで Effect / UI / Pickup の順に積む。*/
				nsJob::JobQueue::GetInstance().EnqueueMain
				([this, step]()
					{
						/* メインスレッドで Effect / UI / Pickup の順に積む。*/
						const auto begin = std::chrono::steady_clock::now();

						/* 0=Effect 1=UI 2=Pickup の順で積む。*/
						if (step == 0)
						{
							prepEffects_.Init();
							nsSystem::nsLog::LoadingLog::Push("prep EffectList " + std::to_string(ElapsedMs(begin)) + "ms");
						}
						else if (step == 1)
						{
							nsUI::InGameUIManager::CreateInstance();
							nsSystem::nsLog::LoadingLog::Push("prep InGameUIManager " + std::to_string(ElapsedMs(begin)) + "ms");
						}
						else if (step == 2)
						{
							prepPickupSpawner_.Spawn("Assets/data/pickupSpawn_stage1.tsv");
							isPickupsSpawned_ = true;
							nsSystem::nsLog::LoadingLog::Push("prep SpawnPickups " + std::to_string(ElapsedMs(begin)) + "ms");
						}

						/* 次のステップを積む。*/
						++worldPrepStep_;
						isWorldPrepEnqueued_ = false;

						/* すべてのステップが終わったら、完了フラグを立てる。*/
						if (worldPrepStep_ >= 3)
							isWorldPrepDone_ = true;
					}
				);
			}
		}
	}
}