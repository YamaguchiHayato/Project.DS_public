#include "stdafx.h"
#include "BilePuddle.h"
#include "Src/System/GamePause.h"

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
		void BilePuddle::Setup(const Vector3& vPos, ICharacter* pVictim)
		{
			/* 着地点と対象を覚える。*/
			vPosition_ = vPos;
			pVictim_ = pVictim;
		}


		bool BilePuddle::Start()
		{
			/* 上限を超えたら一番古い床を消す。*/
			while (static_cast<int>(g_activePuddles.size()) >= MAX_PUDDLE_COUNT)
			{
				BilePuddle* pOldest = g_activePuddles.front();
				g_activePuddles.erase(g_activePuddles.begin());
				if (pOldest != nullptr)
					DeleteGO(pOldest);
			}

			/* 自分を生存リストへ入れる。*/
			g_activePuddles.push_back(this);

			/* 床モデルを置く。Y-up、実寸。最初は小さく出す。*/
			vScale_ = Vector3(SCALE_IN_START, SCALE_IN_START, SCALE_IN_START);
			stModelRender_.Init(PUDDLE_MODEL_PATH, nullptr, 0, enModelUpAxisY);
			stModelRender_.SetScale(vScale_);
			stModelRender_.SetPosition(vPosition_);
			stModelRender_.Update();

			/* 最初のダメージは出現直後に1回入れる。*/
			fTickTimer_ = 0.0f;
			return true;
		}


		void BilePuddle::Update()
		{
			/* ポーズ中は止めない。*/
			if (nsSystem::IsGamePaused())
				return;

			const float fDeltaTime = g_gameTime->GetFrameDeltaTime();

			/* 寿命を進める。切れたら消す。*/
			fLifeTimer_ += fDeltaTime;
			if (fLifeTimer_ >= LIFE_TIME)
			{
				Expire();
				return;
			}

			UpdateScaleIn(fDeltaTime);
			UpdateDamage(fDeltaTime);
			ApplyModelTransform();
		}


		void BilePuddle::Render(RenderContext& rc)
		{
			/* 床を描画する。*/
			stModelRender_.Draw(rc);
		}


		void BilePuddle::UpdateScaleIn(float fDeltaTime)
		{
			/* 出現アニメが終わっていれば等倍のまま。*/
			if (fLifeTimer_ >= SCALE_IN_DURATION)
			{
				vScale_ = Vector3::One;
				return;
			}

			/* 小さい状態から等倍へ線形で伸ばす。*/
			float fRate = fLifeTimer_ / SCALE_IN_DURATION;
			const float fScale = SCALE_IN_START + (1.0f - SCALE_IN_START) * fRate;
			vScale_ = Vector3(fScale, fScale, fScale);
		}


		void BilePuddle::UpdateDamage(float fDeltaTime)
		{
			/* 対象が無いか死んでいれば与えない。*/
			if (pVictim_ == nullptr || pVictim_->IsDead())
				return;

			/* 次のティックまで待つ。*/
			fTickTimer_ -= fDeltaTime;
			if (fTickTimer_ > 0.0f)
				return;

			fTickTimer_ = TICK_INTERVAL;

			/* 水平円の内側だけ見る。*/
			Vector3 vDiff = pVictim_->GetPosition() - vPosition_;
			vDiff.y = 0.0f;
			if (vDiff.Length() > DAMAGE_RADIUS)
				return;

			/* プレイヤーだけ渡しているので、ここは対象へ直接ダメージ。*/
			pVictim_->ApplyDamage(TICK_DAMAGE);
		}


		void BilePuddle::ApplyModelTransform()
		{
			/* 位置と拡縮をモデルへ反映する。*/
			stModelRender_.SetPosition(vPosition_);
			stModelRender_.SetScale(vScale_);
			stModelRender_.Update();
		}


		void BilePuddle::Expire()
		{
			/* 生存リストから自分を外す。*/
			for (auto it = g_activePuddles.begin(); it != g_activePuddles.end(); ++it)
			{
				if (*it == this)
				{
					g_activePuddles.erase(it);
					break;
				}
			}

			/* 自身を削除する。*/
			DeleteGO(this);
		}
	}
}