#include "stdafx.h"
#include "ShaderCompileRunner.h"
#include <chrono>

namespace
{
	using nsApp::nsSystem::nsShaderCompile::ShaderCompileTask;

	const double FRAME_BUDGET_MS = 8.0;	//!< 1フレーム内で追加タスクを回す上限時間（ミリ秒）。

	/*
	 * 事前コンパイル対象一覧。
	 * ModelRender / ポストエフェクト / UIゲージで実際に使うエントリに合わせてある。
	 * 並びは重い本編シェーダーを先にし、メーターが序盤から意味のある速度で進むようにする。
	 */
	const ShaderCompileTask kTasks[] =
	{
		/* 本編モデル（スキンあり／シャドウ受信含む）。*/
		{ "Assets/shader/model.fx", "VSMain", true },
		{ "Assets/shader/model.fx", "VSSkinMain", true },
		{ "Assets/shader/model.fx", "PSNormalMain", false },
		{ "Assets/shader/model.fx", "PSShadowRecieverMain", false },

		/* シャドウマップ生成。*/
		{ "Assets/shader/shadowMap.fx", "VSMain", true },
		{ "Assets/shader/shadowMap.fx", "VSSkinMain", true },
		{ "Assets/shader/shadowMap.fx", "PSShadowCaster", false },

		/* スカイキューブ。*/
		{ "Assets/shader/SkyCubeMap.fx", "VSMain", true },
		{ "Assets/shader/SkyCubeMap.fx", "PSMain", false },

		/* スプライト共通。*/
		{ "Assets/shader/sprite.fx", "VSMain", true },
		{ "Assets/shader/sprite.fx", "PSMain", false },

		/* ポストエフェクト。*/
		{ "Assets/shader/MotionBlur.fx", "VSMain", true },
		{ "Assets/shader/MotionBlur.fx", "PSMain", false },
		{ "Assets/shader/DepthOfField.fx", "VSMain", true },
		{ "Assets/shader/DepthOfField.fx", "PSMain", false },
		{ "Assets/shader/gaussianBlur.fx", "VSXBlur", true },
		{ "Assets/shader/gaussianBlur.fx", "VSYBlur", true },

		/* インゲームUIゲージ。*/
		{ "Assets/shader/HPGauge.fx", "VSMain", true },
		{ "Assets/shader/HPGauge.fx", "PSMain", false },

		/* インゲームUIゲージ。*/
		{ "Assets/shader/HPGauge.fx", "VSMain", true },
		{ "Assets/shader/HPGauge.fx", "PSMain", false },

		/* ローディング画面の爪ハイライト（LoadingScene::Start のコンパイルスパイク防止）。*/
		{ "Assets/shader/Loading/LoadingCircleSweep.fx", "VSMain", true },
		{ "Assets/shader/Loading/LoadingCircleSweep.fx", "PSMain", false },
	};

	const int TASK_COUNT = static_cast<int>(sizeof(kTasks) / sizeof(kTasks[0]));	//!< 事前コンパイル総タスク数。
}


namespace nsApp
{
	namespace nsSystem
	{
		namespace nsShaderCompile
		{
			void ShaderCompileRunner::Reset()
			{
				index_ = 0;
				count_ = TASK_COUNT;
				done_ = (count_ <= 0);
			}


			void ShaderCompileRunner::EnsureInBank(const ShaderCompileTask& task)
			{
				/* 既に同じ path+entry がバンクにあれば再コンパイルしない。*/
				if (g_engine->GetShaderFromBank(task.fxPath, task.entry) != nullptr)
					return;

				/* Material::InitShaders と同じ所有形態で new し、バンクへ渡す。*/
				Shader* shader = new Shader();
				if (task.isVS)
					shader->LoadVS(task.fxPath, task.entry);
				else
					shader->LoadPS(task.fxPath, task.entry);

				/* バンクに登録する。ShaderBank が所有するので、ここでは delete しない。*/
				g_engine->RegistShaderToBank(task.fxPath, task.entry, shader);
			}


			bool ShaderCompileRunner::Step()
			{
				/* すでに完了済みなら何もしない。*/
				if (done_)
					return false;

				/* 時間計測開始。1フレーム内で追加タスクを回す上限時間を設ける。*/
				const auto startTime = std::chrono::steady_clock::now();

				/* 最低1件は必ず実行し、キャッシュ済み等で軽ければ時間予算内だけ連続で進める。*/
				while (index_ < count_)
				{
					/* 現在のタスクを ShaderBank に登録する。既登録なら何もしない。*/
					EnsureInBank(kTasks[index_]);
					++index_;

					/* すべてのタスクを回し終えたら完了フラグを立てる。*/
					if (index_ >= count_)
					{
						/* すべてのタスクを回し終えた。*/
						done_ = true;
						break;
					}
					
					/* 時間予算を超えたらここで止める。*/
					const auto now = std::chrono::steady_clock::now();
					const double elapsedMs = std::chrono::duration<double, std::milli>(now - startTime).count();
					if (elapsedMs >= FRAME_BUDGET_MS)
						break;
				}

				/* まだ残タスクがある場合は true。すべて終わっていれば false。*/
				return !done_;
			}


			float ShaderCompileRunner::GetProgress() const
			{
				/* タスクが0件のときは1.0fを返す。*/
				if (count_ <= 0)
					return 1.0f;

				/* 完了タスク数を全タスク数で割った進捗（0.0〜1.0）を返す。*/
				return static_cast<float>(index_) / static_cast<float>(count_);
			}
		}
	}
}