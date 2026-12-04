/**
 * @file    ShaderCompileRunner.h
 * @brief   シェーダー事前コンパイル実行機の宣言。
 * @details 描画・文言・メーターは持たない。UI（ShaderPreloadUI）から Step / GetProgress だけを呼ばれる。
 *          1フレームあたりの処理時間上限（タイムバジェット）を設けて描画フリーズを防ぐ。
 * @author  Yamaguchi Hayato
 * @date    2026/12/04: 新規作成日。
 */
#pragma once
#include "Src/System/ShaderCompile/ShaderCompileTask.h"

namespace nsApp
{
	namespace nsSystem
	{
		namespace nsShaderCompile
		{
			/**
			 * @class   ShaderCompileRunner
			 * @brief   事前コンパイル対象タスクを順次実行し、ShaderBank へ登録するクラス。
			 */
			class ShaderCompileRunner
			{
			public:
				/* コンストラクタとデストラクタ。*/
				ShaderCompileRunner() = default;
				~ShaderCompileRunner() = default;


			public:
				/**
				 * @brief タスク表を読み込み、進捗インデックスと完了フラグを初期化する。
				 */
				void Reset();

				/**
				 * @brief  未完了ならタイムバジェット内でタスクを進める（最低1件は必ず実行する）。
				 * @return まだ残タスクがある場合は true。すべて終わっていれば false。
				 */
				bool Step();

				/**
				 * @brief  全タスクが終わっているかを取得する。
				 * @return 完了済みなら true。
				 */
				inline bool IsDone() const
				{
					return done_;
				}

				/**
				 * @brief  完了タスク数を全タスク数で割った進捗（0.0〜1.0）を返す。
				 * @return タスクが0件のときは 1.0f。
				 */
				float GetProgress() const;


			private:
				/**
				 * @brief 指定タスクを ShaderBank に登録する。既登録なら何もしない。
				 * @param task コンパイル対象の1件。
				 */
				void EnsureInBank(const ShaderCompileTask& task);


			private:
				int index_ = 0;		//!< 次に実行するタスクの添字。
				int count_ = 0;		//!< 全タスク数。Reset で確定する。
				bool done_ = false;	//!< 全タスク完了フラグ。
			};
		}
	}
}