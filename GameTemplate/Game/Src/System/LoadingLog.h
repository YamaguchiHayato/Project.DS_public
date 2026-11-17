#pragma once
#include <string>

namespace nsApp
{
	namespace nsSystem
	{
		namespace nsLog
		{
			/**
			 * @file LoadingLog.h 
			 * @brief ローディング中のスレッドをデタッチスレッドを用いて監視するクラス。
			 * @autor Yamaguchi Hayato
			 * @note 2026/11/12: 新規作成日。
			 */
			class LoadingLog
			{
			public:
				/**
				 * @brief スレッド4を起動してデタッチスレッドを行う。
				 * @dettails 起動時に1回のみ行う。
				 */
				static void Start();

				/**
				 * @brief ログを1行読む。
				 * @details: どのスレッドからも呼ぶことが可能。
				 * @note: T[n] の Tは Thread のT。
				 * @param message 出力する文字列。先頭に呼んだスレッド番号 [T0] [T1] [T2] が付く。
				 */
				static void Push(const std::string& message);
			};
		}
	}
}