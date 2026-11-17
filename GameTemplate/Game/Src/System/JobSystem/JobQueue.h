#pragma once

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

#include "JobHandle.h"

namespace nsApp
{
	namespace nsJob
	{
		/**
		 * @class JobQueue
		 * @brief ワーカースレッド用キューとメインスレッド用キューを管理する。
		 * @note  ファイル I/O や TSV パースはワーカー、D3D/GPU 初期化や NewGO はメインで実行する。
		 */
		class JobQueue
		{
		public:
			using JobFn = std::function<void()>;

			static JobQueue& GetInstance();

			/**
			 * @brief ワーカースレッドを起動する。
			 * @param workerCount ワーカー数（推奨 2）。
			 */
			void Startup(int workerCount = 2);

			/**
			 * @brief ワーカーを停止し、未処理 Job を完了扱いで捨てる。ゲーム終了時だけ呼ぶ。
			 */
			void Shutdown();

			/**
			 * @brief ワーカースレッドで実行する Job を登録する。
			 * @param work CPU 処理（ファイル読み込み・パースなど）。
			 * @return 完了監視用ハンドル。
			 */
			JobHandle EnqueueWorker(JobFn work);

			/**
			 * @brief メインスレッドで実行する Job を登録する。
			 * @param work GPU 初期化や NewGO などメイン専用処理。
			 * @return 完了監視用ハンドル。
			 */
			JobHandle EnqueueMain(JobFn work);

			/**
			 * @brief メインスレッド用キューを、時間の上限まで処理する。
			 * @note  main.cpp の ExecuteUpdate の前で毎フレーム呼ぶ。
			 */
			void PumpMain();

			/**
			 * @brief ワーカー＋メインの未完了 Job 数（ざっくり進捗用）。
			 * @return 未完了の件数。
			 */
			int GetActiveJobCount() const;

			/**
			 * @brief 今のスレッドのワーカー番号を取得する。
			 * @return メインなら 0、ワーカーなら 1 以降（T1, T2 …）。
			 */
			static int GetCurrentWorkerIndex();


		private:
			/**
			 * @struct JobItem
			 * @brief Job の情報を保持する構造体。
			 */
			struct JobItem
			{
				JobFn work;									//! Job の処理内容。
				std::shared_ptr<std::atomic<int>> remaining;	//! JobHandle と共有する未完了件数。
			};


		private:
			/* コンストラクタとデストラクタ。*/
			JobQueue() = default;
			~JobQueue();

			/* コピームーブを禁止する。*/
			JobQueue(const JobQueue&) = delete;
			JobQueue& operator=(const JobQueue&) = delete;

			/**
			 * @brief ワーカースレッドのループ処理。
			 * @param workerIndex ワーカー番号（1 以降）。
			 */
			void WorkerLoop(int workerIndex);

			/**
			 * @brief 未完了件数 1 の JobItem を作る。
			 * @param work Job の処理内容。
			 * @return 作った JobItem。
			 */
			static JobItem MakeItem(JobFn work);

			/**
			 * @brief Job を実行して未完了件数を減らす。
			 * @param item 実行する Job。
			 */
			static void Run(JobItem& item);


		private:
			std::vector<std::thread> workers_;			//! ワーカースレッド群。
			std::queue<JobItem> workerQueue_;			//! ワーカースレッド用キュー。
			std::queue<JobItem> mainQueue_;				//! メインスレッド用キュー。

			std::mutex workerMutex_;					//! workerQueue_ と isRunning_ の書き込みを守る。
			std::mutex mainMutex_;						//! mainQueue_ を守る。
			std::condition_variable workerCv_;			//! ワーカースレッド用キューの通知用条件変数。

			std::atomic<bool> isRunning_{ false };		//! ワーカースレッドが稼働中か。
			std::atomic<int> activeWorkerJobs_{ 0 };	//! ワーカースレッドの未完了 Job 数。
			std::atomic<int> activeMainJobs_{ 0 };		//! メインスレッドの未完了 Job 数。
		};
	} // namespace nsJob
} // namespace nsApp