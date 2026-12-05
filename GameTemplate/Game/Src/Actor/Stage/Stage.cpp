#include "stdafx.h"
#include "Stage.h"


namespace
{
	const float STAGE_SCALE = 150.0f;		//ステージ大きさ
}

namespace nsApp
{
	namespace nsActor
	{
		const Stage::StageFunc Stage::bindSteps_[] =
		{
			/** ステージモデルの読み込み */
			&Stage::StepStageModel,
			&Stage::StepCollisionModel,
			&Stage::StepGroundModel,
			&Stage::StepBuildCollisions,
		};


		Stage::~Stage()
		{
			/** 静的コリジョンを解放 */
			stageColision_.Release();
			groundCollision_.Release();
		}


		bool Stage::BindStep()
		{
			/** すべての準備が終わっている場合は何もしない。*/
			if(isBuilt_)
				return true;

			/** 現在のステップを実行する。*/
			constexpr int totalSteps = static_cast<int>(sizeof(bindSteps_) / sizeof(bindSteps_[0]));
			if(bindStep_ < totalSteps)
			{
				(this->*bindSteps_[bindStep_])();
				bindStep_++;
			}

			/** すべての準備が終わったか判定する。*/
			if (bindStep_ >= totalSteps)
			{
				isBuilt_ = true;
				return true;
			}

			return false;

		}


		bool Stage::Bind()
		{
			/** 既にBindされている場合は何もしない。*/
			while (!BindStep()) {}

			return true;
		}


		bool Stage::Start()
		{
			return true;
		}


		void Stage::Update()
		{
		}


		void Stage::Render(RenderContext& rc)
		{
			/** コリジョンモデル以外を描画 */
			stageModel_.Draw(rc);
			groundModel_.Draw(rc);
		}


		void Stage::StepStageModel()
		{
			stageModel_.Init("Assets/modelData/stage/FirstStage/firstStage.tkm", nullptr, 0, enModelUpAxisZ);
			stageModel_.SetPosition(Vector3::Zero);
			stageModel_.SetRotation(Quaternion::Identity);
			stageModel_.SetScale(Vector3(STAGE_SCALE, STAGE_SCALE, STAGE_SCALE));
			stageModel_.Update();
		}


		void Stage::StepCollisionModel()
		{
			collisionModel_.Init("Assets/modelData/stage/FirstStage/firstStageCollision.tkm", nullptr, 0, enModelUpAxisZ);
			collisionModel_.SetPosition(Vector3::Zero);
			collisionModel_.SetRotation(Quaternion::Identity);
			collisionModel_.SetScale(Vector3(STAGE_SCALE, STAGE_SCALE, STAGE_SCALE));
			collisionModel_.Update();
		}


		void Stage::StepGroundModel()
		{
			groundModel_.Init("Assets/modelData/stage/FirstStage/Ground.tkm", nullptr, 0, enModelUpAxisZ);
			groundModel_.SetPosition(Vector3::Zero);
			groundModel_.SetRotation(Quaternion::Identity);
			groundModel_.SetScale(Vector3(STAGE_SCALE, STAGE_SCALE, STAGE_SCALE));
			groundModel_.Update();
		}


		void Stage::StepBuildCollisions()
		{
			stageColision_.Release();
			stageColision_.CreateFromModel(collisionModel_.GetModel(), collisionModel_.GetModel().GetWorldMatrix());

			groundCollision_.Release();
			groundCollision_.CreateFromModel(groundModel_.GetModel(), groundModel_.GetModel().GetWorldMatrix());
		}
	}
}