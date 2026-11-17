#include "stdafx.h"
#include "LoadingLog.h"
#include "Src/System/JobSystem/JobQueue.h"

// ライブラリ。
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace
{
	/* detach した T4 が終了時も待機しているため、破棄しない（静的破棄で待機中の cv を壊さないように）。*/
	std::mutex* LOG_MUTEX = new std::mutex();								//! logLines の排他制御。
	std::condition_variable* LOG_CONDITION = new std::condition_variable();	//! 行の追加を T4 に知らせる。
	std::deque<std::string>* LOG_LINES = new std::deque<std::string>();		//! T4 が書き出す前の行。
	bool LOG_STARTED = false; //! ログ出力スレッドが起動済みか。
}


namespace nsApp
{
	namespace nsSystem
	{
		namespace nsLog
		{
			void LoadingLog::Start()
			{
				/* ログ出力スレッドを起動する。*/
				if (LOG_STARTED)
					return;

				/* 二重起動を防ぐ。*/
				LOG_STARTED = true;

				/* T4: 行が来るまで待ち、1行ずつ出力する。　終了を待たないのでdetachする。*/
				std::thread([]
				{
					/* T4 はジョブシステムのスレッドではないので、ジョブシステムの終了を待たずに終了する。*/
					for (;;)
					{
						/* 行が来るまで待つ。*/
						std::string line;
						{
							/* ログ行が来るまで待つ。*/
							std::unique_lock<std::mutex> lock(*LOG_MUTEX);
							LOG_CONDITION->wait(lock, [] { return !LOG_LINES->empty(); });
							line = std::move(LOG_LINES->front());
							LOG_LINES->pop_front();
						}

						/* デバッグ出力する。*/
						line += "\n";
						OutputDebugStringA(line.c_str());
					}
				}).detach();
			}


			void LoadingLog::Push(const std::string& message)
			{
				/* スレッド番号付きのログメッセージ文字列を生成。*/
				const std::string line = "[T" + std::to_string(nsJob::JobQueue::GetCurrentWorkerIndex()) + "] " + message;

				/* ログ行を追加する。*/
				{
					/* 排他制御して追加する。*/
					std::lock_guard<std::mutex> lock(*LOG_MUTEX);
					LOG_LINES->push_back(line);
				}

				/* T4 に行が来たことを知らせる。*/
				LOG_CONDITION->notify_one();
				
			}
		}
	}
}