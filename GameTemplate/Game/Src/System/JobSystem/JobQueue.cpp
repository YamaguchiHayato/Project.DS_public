#include "stdafx.h"
#include "JobQueue.h"
#include "JobHandle.h"
#include <chrono>

namespace
{
	const int MAX_WORKER_COUNT = 8;				//! ワーカー数の上限。
	const float MAIN_BUDGET_MS = 8.0f;			//! PumpMain が1フレームに使う上限(ミリ秒)。

	thread_local int currentWorkerIndex = 0;	//! 0 はメイン、1 以降はワーカー番号。
}

namespace nsApp
{
	namespace nsJob
	{
		JobQueue& JobQueue::GetInstance()
		{
			/* インスタンスを返す。*/
			static JobQueue instance;
			return instance;
		}


		JobQueue::~JobQueue()
		{
			/* Shutdown を呼び忘れてもスレッドを残さない。*/
			Shutdown();
		}


		void JobQueue::Startup(int workerCount)
		{
			/* すでに起動済みなら何もしない。*/
			if (isRunning_)
				return;

			/* ワーカー数を 1 〜 MAX_WORKER_COUNT に収める。*/
			if (workerCount < 1)
				workerCount = 1;
			if (workerCount > MAX_WORKER_COUNT)
				workerCount = MAX_WORKER_COUNT;

			isRunning_ = true;

			/* ワーカースレッドを起動する。番号は T1 から。*/
			workers_.reserve(static_cast<size_t>(workerCount));
			for (int i = 0; i < workerCount; ++i)
				workers_.emplace_back([this, i]() { WorkerLoop(i + 1); });
		}


		void JobQueue::Shutdown()
		{
			/* すでに停止済みなら何もしない。*/
			if (!isRunning_)
				return;

			/* wait に入る直前のワーカーが通知を取りこぼさないよう、ロック内で止める。*/
			{
				std::lock_guard<std::mutex> lock(workerMutex_);
				isRunning_ = false;
			}
			workerCv_.notify_all();

			/* ワーカースレッドの終了を待つ。*/
			for (std::thread& worker : workers_)
			{
				if (worker.joinable())
					worker.join();
			}
			workers_.clear();

			/* 捨てた Job は完了扱いにする。IsDone を見ている側が止まらないように。*/
			{
				std::lock_guard<std::mutex> lock(workerMutex_);
				while (!workerQueue_.empty())
				{
					workerQueue_.front().remaining->store(0);
					workerQueue_.pop();
				}
			}
			{
				std::lock_guard<std::mutex> lock(mainMutex_);
				while (!mainQueue_.empty())
				{
					mainQueue_.front().remaining->store(0);
					mainQueue_.pop();
				}
			}
			activeWorkerJobs_ = 0;
			activeMainJobs_ = 0;
		}


		JobHandle JobQueue::EnqueueWorker(JobFn work)
		{
			JobItem item = MakeItem(std::move(work));
			JobHandle handle(item.remaining);

			/* ワーカーが先に終えて減算しないよう、積む前に数える。*/
			++activeWorkerJobs_;
			{
				std::lock_guard<std::mutex> lock(workerMutex_);
				workerQueue_.push(std::move(item));
			}

			/* ワーカースレッドに通知する。*/
			workerCv_.notify_one();
			return handle;
		}


		JobHandle JobQueue::EnqueueMain(JobFn work)
		{
			JobItem item = MakeItem(std::move(work));
			JobHandle handle(item.remaining);

			/* PumpMain が先に終えて減算しないよう、積む前に数える。*/
			++activeMainJobs_;
			{
				std::lock_guard<std::mutex> lock(mainMutex_);
				mainQueue_.push(std::move(item));
			}
			return handle;
		}


		void JobQueue::PumpMain()
		{
			const auto begin = std::chrono::steady_clock::now();

			for (;;)
			{
				/* メインスレッド用キューから Job を取得する。*/
				JobItem item;
				{
					std::lock_guard<std::mutex> lock(mainMutex_);
					if (mainQueue_.empty())
						break;

					item = std::move(mainQueue_.front());
					mainQueue_.pop();
				}

				Run(item);
				--activeMainJobs_;

				/* 1件は必ず進める。上限を超えたら残りは次フレーム。*/
				const std::chrono::duration<float, std::milli> used = std::chrono::steady_clock::now() - begin;
				if (used.count() >= MAIN_BUDGET_MS)
					break;
			}
		}


		int JobQueue::GetActiveJobCount() const
		{
			/* ワーカースレッドとメインスレッドの未完了 Job 数を返す。*/
			return activeWorkerJobs_.load() + activeMainJobs_.load();
		}


		int JobQueue::GetCurrentWorkerIndex()
		{
			return currentWorkerIndex;
		}


		void JobQueue::WorkerLoop(int workerIndex)
		{
			currentWorkerIndex = workerIndex;

			for (;;)
			{
				/* ワーカースレッド用キューから Job を取得する。*/
				JobItem item;
				{
					std::unique_lock<std::mutex> lock(workerMutex_);
					workerCv_.wait(lock, [this]() { return !isRunning_ || !workerQueue_.empty(); });

					/* ワーカースレッドが停止中ならループを抜ける。*/
					if (!isRunning_)
						return;

					item = std::move(workerQueue_.front());
					workerQueue_.pop();
				}

				Run(item);
				--activeWorkerJobs_;
			}
		}


		JobQueue::JobItem JobQueue::MakeItem(JobFn work)
		{
			JobItem item;
			item.work = std::move(work);
			item.remaining = std::make_shared<std::atomic<int>>(1);
			return item;
		}


		void JobQueue::Run(JobItem& item)
		{
			/* 例外がスレッドの外へ抜けると terminate するので、ここで止める。*/
			try
			{
				if (item.work)
					item.work();
			}
			catch (...)
			{
				OutputDebugStringA("JobQueue: job exception\n");
			}

			/* 完了を JobHandle に伝える。*/
			item.remaining->fetch_sub(1);
		}
	} // namespace nsJob
} // namespace nsApp