#include "stdafx.h"
#include "PipeBomb.h"
#include "Src/Actor/Character/Player/Player.h"
#include "Src/Actor/Character/Enemy/CommonEnemy.h"
#include "Src/Combat/HitBoxSet.h"
#include "Src/Event/EventBus.h"
#include "Src/System/GamePause.h"

namespace
{
	constexpr const char* PIPE_BOMB_MODEL_PATH = "Assets/modelData/zombie/Bite/vomit_sphere.tkm"; //! 仮モデル（VolumePointLight は重い）。
	constexpr float THROW_SPEED = 900.0f;			//! 前方への初速。
	constexpr float THROW_UP = 300.0f;				//! 上方向への初速(山なりに投げる)。
	constexpr float GRAVITY = 980.0f;				//! 重力加速度。
	constexpr float GROUND_HEIGHT = 0.0f;			//! 着地する高さ(床)。
	constexpr float BASE_SCALE = 0.45f;				//! 表示サイズ（vomit_sphere 用。旧12は巨大）。
	constexpr float BLINK_SCALE = 0.2f;				//! 明滅で大きくなる量。
	constexpr float BLINK_SPEED_MIN = 6.0f;			//! 投げた直後の明滅の速さ。
	constexpr float BLINK_SPEED_MAX = 30.0f;		//! 起爆直前の明滅の速さ。
	constexpr float FUSE_TIME = 6.0f;				//! 着地してから爆発するまでの時間(秒)。本家と同じくらい。
	constexpr float ATTRACT_RADIUS = 400.0f;		//! この距離の雑魚を引き寄せる。敵のアグロ距離より少し広い程度にしている。
	constexpr float ATTRACT_INTERVAL = 0.2f;		//! 引き寄せを見直す間隔(秒)。毎フレーム全敵を見ないため。
	constexpr float EXPLODE_RADIUS = 350.0f;		//! 爆発の有効半径。
	constexpr int EXPLODE_DAMAGE = 100;				//! 爆発の威力(範囲内の敵へ)。雑魚は確実に倒せる量。
	constexpr int DECOY_HP = 100000;				//! おとりとして殴られても尽きないHP。
	constexpr float EXPLODE_EFFECT_HEIGHT = 50.0f;	//! 爆発エフェクトを出す高さ。
}

namespace nsApp
{
	namespace nsItem
	{
		bool PipeBomb::Start()
		{
			/* 敵に狙われても「倒された」ことにならないよう、HPは大きく持つ。*/
			stCharacterStatus_.stHp_.iMaxHP_ = DECOY_HP;
			stCharacterStatus_.stHp_.iCurrentHP_ = DECOY_HP;

			/* 仮モデルを配置して姿勢を更新する。*/
			stModelRender_.Init(PIPE_BOMB_MODEL_PATH, nullptr, 0, enModelUpAxisY);
			stModelRender_.SetScale(Vector3(BASE_SCALE, BASE_SCALE, BASE_SCALE));
			stModelRender_.SetPosition(vPosition_);
			stModelRender_.Update();

			/* 起爆までの信管タイマーを初期化する。*/
			fFuse_ = FUSE_TIME;
			return true;
		}


		void PipeBomb::Update()
		{
			/* ICharacter(Actor)の共通更新処理。*/
			ICharacter::Update();

			/* ポーズ中は止める。*/
			if (nsSystem::IsGamePaused())
				return;

			/* 投擲移動・敵の引き寄せ・明滅演出を1フレーム進める。*/
			const float fDeltaTime = g_gameTime->GetFrameDeltaTime();
			UpdateFlight(fDeltaTime);
			UpdateAttract(fDeltaTime);
			UpdateBlink(fDeltaTime);

			/* 信管は投げた瞬間から進む。切れたら爆発して消える。*/
			fFuse_ -= fDeltaTime;
			if (fFuse_ <= 0.0f)
			{
				Explode();
				DeleteGO(this);
				return;
			}

			/* 現在座標をモデルへ反映する。*/
			stModelRender_.SetPosition(vPosition_);
			stModelRender_.Update();
		}


		void PipeBomb::UpdateFlight(float fDeltaTime)
		{
			/* 着地したら転がらずその場に止まる。*/
			if (bIsLanded_)
				return;

			/* 簡易物理: 重力で放物線を描く。*/
			vVelocity_.y -= GRAVITY * fDeltaTime;
			vPosition_ += vVelocity_ * fDeltaTime;

			/* 床に着いたら止める。*/
			if (vPosition_.y <= GROUND_HEIGHT)
			{
				vPosition_.y = GROUND_HEIGHT;
				vVelocity_ = Vector3::Zero;
				bIsLanded_ = true;
			}
		}


		void PipeBomb::UpdateAttract(float fDeltaTime)
		{
			/* 毎フレーム全敵を見ないよう、一定間隔で見直す。*/
			fAttractTimer_ -= fDeltaTime;
			if (fAttractTimer_ > 0.0f)
				return;

			fAttractTimer_ = ATTRACT_INTERVAL;

			/* 近くの雑魚の追跡対象を自分に向ける。敵は自分の位置へ向かって来て殴る(HPは尽きない)。*/
			for (nsActor::CommonEnemy* pEnemy : FindGOs<nsActor::CommonEnemy>("commonEnemy"))
			{
				/* nullptr チェック。*/
				if (pEnemy == nullptr)
					continue;

				/* 水平方向の距離だけで判定する。*/
				Vector3 vDiff = pEnemy->GetPosition() - vPosition_;
				vDiff.y = 0.0f;
				if (vDiff.Length() > ATTRACT_RADIUS)
					continue;

				/* 追跡対象を自分に向ける。敵は自分の位置へ向かって来て殴る(HPは尽きない)。*/
				pEnemy->SetTarget(this);
			}
		}


		void PipeBomb::UpdateBlink(float fDeltaTime)
		{
			/* 残り時間が短いほど速く明滅させ、もう爆発すると分かるようにする。*/
			const float fRemainRate = (FUSE_TIME > 0.0f) ? (fFuse_ / FUSE_TIME) : 0.0f;
			const float fBlinkSpeed = BLINK_SPEED_MAX + (BLINK_SPEED_MIN - BLINK_SPEED_MAX) * fRemainRate;
			fBlinkPhase_ += fBlinkSpeed * fDeltaTime;

			/* sin波(-1〜1)を0〜1へ均して大きさに足す。*/
			const float fBlink = sinf(fBlinkPhase_) * 0.5f + 0.5f;
			const float fScale = BASE_SCALE + BLINK_SCALE * fBlink;
			stModelRender_.SetScale(Vector3(fScale, fScale, fScale));
		}


		void PipeBomb::RestoreEnemyTargets()
		{
			/* 戻す先のプレイヤー。シーンの片付け中などで居なければ何もできない。*/
			nsActor::Player* pPlayer = FindGO<nsActor::Player>("player");
			if (pPlayer == nullptr)
				return;

			/* 爆発で倒されなかった敵の追跡対象をプレイヤーへ戻す。*/
			for (nsActor::CommonEnemy* pEnemy : FindGOs<nsActor::CommonEnemy>("commonEnemy"))
			{
				/* nullptr チェック。*/
				if (pEnemy != nullptr)
					pEnemy->SetTarget(pPlayer);
			}
		}


		void PipeBomb::Explode()
		{
			/* 爆発エフェクトを出す。 */
			nsEvent::EventBus* pBus = FindGO<nsEvent::EventBus>("eventBus");

			/* 爆発エフェクト(大きめの閃光)。*/
			if (pBus != nullptr)
			{
				/* 爆発エフェクトを出す。*/
				nsEvent::GameEvent stEvent;
				stEvent.enType_ = nsEvent::EnGameEvent::BombExploded;
				stEvent.vPosition_ = vPosition_;
				stEvent.vPosition_.y += EXPLODE_EFFECT_HEIGHT;
				pBus->Publish(stEvent);
			}

			/* 撃破エフェクトを出す高さ(胸のあたり)。*/
			const float fKillHeight = nsCombat::HitBoxSet::GetShared(CharacterModelType::Common).GetHeight() * 0.5f;

			/* 有効半径内の敵にまとめてダメージを与える。*/
			for (nsActor::CommonEnemy* pEnemy : FindGOs<nsActor::CommonEnemy>("commonEnemy"))
			{
				/* nullptr チェック。*/
				if (pEnemy == nullptr)
					continue;

				/* 爆発の有効半径内に居るか。*/
				Vector3 vDiff = pEnemy->GetPosition() - vPosition_;
				if (vDiff.Length() > EXPLODE_RADIUS)
					continue;

				/* 爆発ダメージを与える。雑魚は確実に倒せる量。*/
				pEnemy->ApplyDamage(EXPLODE_DAMAGE);

				/* 被弾の演出。*/
				Vector3 vHitPos = pEnemy->GetPosition();
				vHitPos.y += fKillHeight;
				if (pBus != nullptr)
				{
					/* 撃破エフェクトを出す。*/
					nsEvent::GameEvent stHitEvent;
					stHitEvent.enType_ = nsEvent::EnGameEvent::BulletHit;
					stHitEvent.vPosition_ = vHitPos;
					stHitEvent.iParam_ = EXPLODE_DAMAGE;
					pBus->Publish(stHitEvent);
				}

				/* 倒したら撃破の通知(戦績に数える)を出して退場させる。*/
				if (!pEnemy->IsDead())
					continue;

				/* 撃破エフェクトを出す高さ(胸のあたり)。*/
				if (pBus != nullptr)
				{
					/* 撃破通知を出す。戦績に数える。*/
					nsEvent::GameEvent stKillEvent;
					stKillEvent.enType_ = nsEvent::EnGameEvent::EnemyKilled;
					stKillEvent.vPosition_ = vHitPos;
					pBus->Publish(stKillEvent);
				}
			}

			/* 自分が消える前に、生き残った敵の追跡対象をプレイヤーへ戻す。*/
			RestoreEnemyTargets();
		}


		void PipeBomb::Render(RenderContext& rc)
		{
			stModelRender_.Draw(rc);
		}


		void PipeBomb::Setup(const Vector3& vPos, const Vector3& vDir)
		{
			/* 投げた位置と方向を設定する。*/
			vPosition_ = vPos;

			/* 前方＋上方向の初速で山なりに投げる。*/
			Vector3 vNormalized = vDir;
			vNormalized.Normalize();

			/* 前方初速＋上方向初速で山なりに飛ばす。*/
			vVelocity_ = vNormalized * THROW_SPEED;
			vVelocity_.y += THROW_UP;
		}
	}
}
