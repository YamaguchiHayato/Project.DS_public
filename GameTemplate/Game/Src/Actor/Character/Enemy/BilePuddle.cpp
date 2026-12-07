#include "stdafx.h"
#include "BilePuddle.h"
#include "Src/System/GamePause.h"
#include <algorithm>

namespace
{
	const char* PUDDLE_MODEL_PATH = "Assets/modelData/zombie/Bite/vomit.tkm"; //! 床の tkm。
	const float LIFE_TIME = 6.0f; //! 床が残る時間（秒）。
	const float TICK_INTERVAL = 0.5f; //! ダメージ間隔（秒）。
	const float DAMAGE_RADIUS = 80.0f; //! ダメージ円の半径。
	const int TICK_DAMAGE = 8; //! 1回あたりのダメージ。
	const int MAX_PUDDLE_COUNT = 3; //! 同時に出せる床の上限。
	const float SCALE_IN_DURATION = 0.15f; //! 出現時に拡げる時間（秒）。
	const float SCALE_IN_START = 0.2f; //! 出現直後の倍率。

	std::vector<nsApp::nsActor::BilePuddle*> g_activePuddles; //! 生存中の床。上限管理用。
}

namespace nsApp
{
	namespace nsActor
	{
		BilePuddle::~BilePuddle()
		{
			/* 寿命切れだけでなく、シーン終了で破棄された床も上限管理から外す。*/
			const auto it = std::find(g_activePuddles.begin(), g_activePuddles.end(), this);
			if (it != g_activePuddles.end())
				g_activePuddles.erase(it);
		}


		void BilePuddle::Setup(const Vector3& pos, ICharacter* victim)
		{
			/* 着地点と対象を覚える。*/
			position_ = pos;
			victim_ = victim;
		}


		bool BilePuddle::Start()
		{
			/* 上限を超えたら一番古い床を消す。*/
			while (static_cast<int>(g_activePuddles.size()) >= MAX_PUDDLE_COUNT)
			{
				BilePuddle* oldest = g_activePuddles.front();
				g_activePuddles.erase(g_activePuddles.begin());
				if (oldest != nullptr)
					DeleteGO(oldest);
			}

			/* 自分を生存リストへ入れる。*/
			g_activePuddles.push_back(this);

			/* 最初は小さく出す。*/
			scale_ = Vector3(SCALE_IN_START, SCALE_IN_START, SCALE_IN_START);

			/* 床モデルを置く。Max が Z-up なので寝かす。*/
			modelRender_.Init(PUDDLE_MODEL_PATH, nullptr, 0, enModelUpAxisZ);
			modelRender_.SetScale(scale_);
			modelRender_.SetPosition(position_);
			modelRender_.Update();

			/* 最初のダメージは出現直後に1回入れる。*/
			tickTimer_ = 0.0f;
			return true;
		}


		void BilePuddle::Update()
		{
			/* ポーズ中は止める。*/
			if (nsSystem::IsGamePaused())
				return;

			/* 今フレームの経過時間を覚える。*/
			deltaTime_ = g_gameTime->GetFrameDeltaTime();

			/* 寿命を進める。切れたら消す。*/
			lifeTimer_ += deltaTime_;
			if (lifeTimer_ >= LIFE_TIME)
			{
				DeleteGO(this);
				return;
			}

			/* 出現の拡縮とダメージを進める。*/
			UpdateScaleIn();
			UpdateDamage();

			/* 位置と拡縮をモデルへ反映する。*/
			ApplyModelTransform();
		}


		void BilePuddle::Render(RenderContext& rc)
		{
			/* 床を描画する。*/
			modelRender_.Draw(rc);
		}


		void BilePuddle::UpdateScaleIn()
		{
			/* 出現アニメが終わっていれば等倍のまま。*/
			if (lifeTimer_ >= SCALE_IN_DURATION)
			{
				scale_ = Vector3::One;
				return;
			}

			/* 小さい状態から等倍へ線形で伸ばす。*/
			scaleRate_ = lifeTimer_ / SCALE_IN_DURATION;
			scale_ = Vector3(
				SCALE_IN_START + (1.0f - SCALE_IN_START) * scaleRate_,
				SCALE_IN_START + (1.0f - SCALE_IN_START) * scaleRate_,
				SCALE_IN_START + (1.0f - SCALE_IN_START) * scaleRate_);
		}


		void BilePuddle::UpdateDamage()
		{
			/* 対象が無いか死んでいれば与えない。*/
			if (victim_ == nullptr || victim_->IsDead())
				return;

			/* 次のティックまで待つ。*/
			tickTimer_ -= deltaTime_;
			if (tickTimer_ > 0.0f)
				return;

			/* 次のダメージまでの待ちを戻す。*/
			tickTimer_ = TICK_INTERVAL;

			/* 水平円の内側だけ見る。*/
			toVictim_ = victim_->GetPosition() - position_;
			toVictim_.y = 0.0f;
			if (toVictim_.Length() > DAMAGE_RADIUS)
				return;

			/* プレイヤーだけ渡しているので、ここは対象へ直接ダメージ。*/
			victim_->ApplyHazardDamage(TICK_DAMAGE);
		}


		void BilePuddle::ApplyModelTransform()
		{
			/* 位置と拡縮をモデルへ反映する。*/
			modelRender_.SetPosition(position_);
			modelRender_.SetScale(scale_);
			modelRender_.Update();
		}
	}
}
