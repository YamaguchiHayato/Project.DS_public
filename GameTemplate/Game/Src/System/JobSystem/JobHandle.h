#pragma once

#include <atomic>
#include <memory>
#include <thread>

namespace nsApp
{
	namespace nsJob
	{
		/**
		 * @class JobHandle
		 * @brief 非同期 Job の完了状態を表すハンドル。
		 * @note  未完了の件数が 0 になったら完了。1件の Job は 1 から始まる。
		 */
		class JobHandle
		{
		public:
			/* コンストラクタ。*/
			JobHandle() = default;

			/* コピーは許可する。同じ Job を複数箇所から監視できる。*/
			JobHandle(const JobHandle&) = default;
			JobHandle& operator=(const JobHandle&) = default;


		public:
			/**
			 * @brief JobHandle をリセットする。
			 */
			inline void Reset()
			{
				remaining_.reset();
			}

			/**
			 * @brief 有効なハンドルか。
			 * @return Job を監視していれば true。
			 */
			inline bool IsValid() const
			{
				return remaining_ != nullptr;
			}

			/**
			 * @brief Job が完了したか。
			 * @return 完了していれば true。無効なハンドルは完了扱い。
			 */
			inline bool IsDone() const
			{
				return remaining_ == nullptr || remaining_->load() == 0;
			}

			/**
			 * @brief 完了するまでブロックする（デバッグ用。メインスレッドで呼ぶと画面が止まる）。
			 */
			inline void Wait() const
			{
				/* 無効なハンドルは操作しない。*/
				while (!IsDone())
					std::this_thread::yield();
			}


		private:
			friend class JobQueue;

			/**
			 * @brief 未完了件数のカウンターを受け取る。
			 * @param remaining JobQueue と共有するカウンター。
			 */
			explicit JobHandle(std::shared_ptr<std::atomic<int>> remaining) : remaining_(std::move(remaining)){}


		private:
			std::shared_ptr<std::atomic<int>> remaining_;	//! 未完了の件数。
		};
	} // namespace nsJob
} // namespace nsApp