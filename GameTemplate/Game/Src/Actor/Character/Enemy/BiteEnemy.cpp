#include "stdafx.h"
#include "BiteEnemy.h"
#include "BileGlob.h"
#include "Src/Actor/Character/Enemy/State/EnemyIdleState.h"
#include "Src/System/GamePause.h"
#include "Src/Data/EnemyStatusTable.h"

namespace
{
	const float ANIM_INTERPOLATE_TIME = 0.2f; //! アニメ切替の補間時間。
	const Vector3 POOL_PARK_POSITION = { 0.0f, -100000.0f, 0.0f }; //! プール待機中の退避先。
}

namespace nsApp
{
	namespace nsActor
	{
		Vector3 BiteEnemy::GetFacingDirection() const
		{
			/* モデルの初期前方軸へ現在の向き回転を適用して正面方向を返す。*/
			Vector3 vForward = Vector3::AxisZ;
			look_.Apply(vForward);
			return vForward;
		}

#define TYPE_BITE CharacterModelType::Bite


		void BiteEnemy::InitCharacterModel()
		{
			/* モデルの種類をセットする。*/
			animation_.Initialize(TYPE_BITE);

			/* Bite フォルダのクリップを読む。*/
			animation_.LoadAnimation();

			/* モデルとアニメクリップを結びつける。*/
			stModel_.LoadCharacterModel(TYPE_BITE, animation_.GetAnimatiocClip(), animation_.GetAnimationClips());

			/* モデルの大きさをセットする。*/
			stModel_.SetCharacterScale(Vector3::One);

			/* 初期座標をセットする。*/
			stModel_.SetPosition(position_);

			/* 重力を有効化する。*/
			movement_.SetGravityEnabled(true);
			stModel_.Update();

			/* 初期のアニメーションをセットする。*/
			playingAnimation_ = -1;
			PlayIdle();
		}


		bool BiteEnemy::Start()
		{
			/* カプセルで壁（PhysicsStaticObject）と当たる。*/
			movement_.Init(20.0f, 145.0f, position_);

			/* 視線判定の目の高さを設定する。*/
			sightCheck_.SetEyeHeight(130.0f);

			/* TSV の Bite 行から体力などを取る。*/
			status_ = nsData::EnemyStatusTable::Get(nsActor::EnEnemyType::Bite);
			stCharacterStatus_.stHp_.iMaxHP_ = status_.iMaxHp_;
			stCharacterStatus_.stHp_.iCurrentHP_ = status_.iMaxHp_;

			/* 遷移樹を所有者に結び、Bite の枝を組む。*/
			transition_.Bind(this);
			transition_.BuildBiteTree();

			/* 最初は待機ステートから始める。*/
			pStateMachine_->ChangeState(new EnemyIdleState());
			transition_.SetCurrentState(EnEnemyState::Idle);

			/* プール待機中はモデルを読まない。*/
			if (poolInactive_)
			{
				Deactivate();
			}
			else
			{
				EnsureCharacterModelLoaded();
				stModel_.SetCharacterScale(Vector3::One);
				modelAlpha_ = 1.0f;
				stModel_.SetAlpha(modelAlpha_);
				ApplyModelTransform();
			}

			return true;
		}


		void BiteEnemy::Update()
		{
			/* プールで待機中は更新しない。*/
			if (poolInactive_)
				return;

			/* ポーズ中や、弾が命中して一瞬止まっている間は動かさない。*/
			if (nsSystem::IsGamePaused() || IsHitStopped(g_gameTime->GetFrameDeltaTime()))
				return;

			/* 今フレームの経過時間と今の節を覚える。*/
			deltaTime_ = g_gameTime->GetFrameDeltaTime();
			currentState_ = transition_.GetCurrentState();

			/* 死亡以外は吐くタイマーを進める。*/
			if (currentState_ != EnEnemyState::Death)
			{
				attackTimer_ += deltaTime_;
				stModel_.SetCharacterScale(Vector3::One * 0.01f);
			}

			/* ステートマシーンを更新する（遷移は State 内の TryChangeState）。*/
			ICharacter::Update();

			/* 待機・ゲロ・近接中は入力ゼロで重力だけ掛ける。*/
			if (currentState_ == EnEnemyState::Idle || currentState_ == EnEnemyState::Wander
				|| currentState_ == EnEnemyState::Attack || currentState_ == EnEnemyState::Melee)
			{
				position_ = movement_.Execute(Vector3::Zero, deltaTime_);
			}

			/* 死亡以外は表示倍率を戻す。*/
			if (currentState_ != EnEnemyState::Death)
				stModel_.SetCharacterScale(Vector3::One);

			/* 重力を有効化したまま、位置をモデルへ反映する。*/
			movement_.SetGravityEnabled(true);
			ApplyModelTransform();

			/* 流血OFF時の赤点滅を進める。*/
			UpdateHitFlash(deltaTime_);
		}


		void BiteEnemy::Render(RenderContext& rc)
		{
			/* プールで待機中は描画しない。*/
			if (poolInactive_)
				return;

			/* ICharacter::stModel_ を描画する。*/
			ICharacter::Render(rc);
		}


		void BiteEnemy::UpdateToTargetVector()
		{
			/* 対象が無ければゼロベクトルにする。*/
			if (target_ == nullptr)
			{
				toTarget_ = Vector3::Zero;
				return;
			}

			/* 高さは無視した対象へのベクトルを作る。*/
			toTarget_ = target_->GetPosition() - position_;
			toTarget_.y = 0.0f;
		}


		float BiteEnemy::GetDistanceToTarget()
		{
			/* 対象へのベクトルを更新して長さを返す。*/
			UpdateToTargetVector();
			return toTarget_.Length();
		}


		bool BiteEnemy::IsTargetInAggroRange()
		{
			/* アグロ円以内なら true。*/
			return GetDistanceToTarget() <= status_.fAggroRange_;
		}


		bool BiteEnemy::IsTargetInAttackRange()
		{
			/* 吐く距離以内なら true。*/
			return GetDistanceToTarget() <= status_.fAttackRange_;
		}


		bool BiteEnemy::IsTargetVisible() const
		{
			/* 対象が無ければ視線は通らない。*/
			if (target_ == nullptr)
				return false;

			/* 自分の目の高さを始点にする。*/
			eyeFrom_ = position_;
			eyeFrom_.y += sightCheck_.GetEyeHeight();

			/* 対象の目の高さを終点にする。*/
			eyeTo_ = target_->GetPosition();
			eyeTo_.y += sightCheck_.GetEyeHeight();

			/* 対象の目の高さまでの視線が通っていれば true。*/
			return sightCheck_.HasClearSight(eyeFrom_, eyeTo_);
		}


		bool BiteEnemy::TryChangeState()
		{
			/* 遷移の判断は Transition に任せる。*/
			return transition_.TryChangeState();
		}


		void BiteEnemy::NotifyEnemyState(EnEnemyState state)
		{
			/* 樹の「今の節」を State の Enter と揃える。*/
			transition_.SetCurrentState(state);
		}


		nsState::StateMachine<Actor>* BiteEnemy::GetStateMachine()
		{
			/* Transition など外部から ChangeState できるように公開する。*/
			return pStateMachine_;
		}


		void BiteEnemy::LookAtTarget()
		{
			/* アグロ円外なら向きを変えない。*/
			if (!IsTargetInAggroRange())
				return;

			/* 対象へのベクトルを更新する。*/
			UpdateToTargetVector();

			/* ベクトルが無ければ向きを変えない。*/
			if (toTarget_.Length() <= 0.0f)
				return;

			/* 対象の方向を向く。*/
			look_.SetRotationY(atan2f(toTarget_.x, toTarget_.z));
			stModel_.SettRotation(look_);
		}


		void BiteEnemy::MoveToTarget()
		{
			/* 対象が無ければ動かない。*/
			if (target_ == nullptr)
				return;

			/* 対象の方向を向く。*/
			LookAtTarget();

			/* 吐く距離内ならその場にとどめる。*/
			if (IsTargetInAttackRange())
			{
				/* 吐く距離内では移動速度をゼロにして、CharacterMovement に計算させる。*/
				position_ = movement_.Execute(Vector3::Zero, deltaTime_);
				return;
			}

			/* 目標へ向かう移動計算は CharacterMovement クラスに一任する。*/
			position_ = movement_.MoveToward(target_->GetPosition(), status_.fChaseSpeed_, deltaTime_);
		}


		void BiteEnemy::AttackTarget()
		{
			/* 対象が無ければ攻撃しない。*/
			if (target_ == nullptr)
				return;

			/* 対象が死亡していれば攻撃しない。*/
			if (target_->IsDead())
				return;

			/* 対象の方向を向く。*/
			LookAtTarget();

			/* 吐くモーション中は玉を出さない。*/
			if (stModel_.IsPlayAnimation())
				return;

			/* 攻撃間隔が残っているなら吐かない。*/
			if (attackTimer_ < attackInterval_)
				return;

			/* 間隔は満たしたがモーション前なら、先に Bite.tka を再生する。*/
			if (!vomitAnimStarted_)
			{
				PlayAttack();
				return;
			}

			/* 口元から少し前へ出す。*/
			mouthPosition_ = position_;
			mouthPosition_.y += mouthHeight_;
			spitForward_ = Vector3::Front;
			look_.Apply(spitForward_);
			mouthPosition_ += spitForward_ * mouthForward_;

			/* 前方と上方向の初速を組む。*/
			spitVelocity_ = spitForward_ * spitSpeed_;
			spitVelocity_.y += spitUpSpeed_;

			/* 玉を出して、次の吐くまで待つ。*/
			BileGlob* glob = NewGO<BileGlob>(0, "bileGlob");
			glob->Setup(mouthPosition_, spitVelocity_, target_);
			attackTimer_ = 0.0f;
			vomitAnimStarted_ = false;
		}


		void BiteEnemy::ApplyModelTransform()
		{
			/* 位置と向きをモデルへ反映する。*/
			stModel_.SetPosition(position_);
			stModel_.SettRotation(look_);
			stModel_.Update();
		}


		void BiteEnemy::PlayAnimation(int animationNumber)
		{
			/* 同じアニメなら再生し直さない。*/
			if (playingAnimation_ == animationNumber)
				return;

			/* 指定アニメを再生する。*/
			playingAnimation_ = animationNumber;
			stModel_.PlayAnimation(animationNumber, ANIM_INTERPOLATE_TIME);
		}


		void BiteEnemy::PlayIdle()
		{
			/* 待機を再生する。*/
			PlayAnimation(animation_.GetBasicAnimationIndex(ANIM_LIST::Idle));
		}


		void BiteEnemy::PlayWalk()
		{
			/* 歩きを再生する。*/
			PlayAnimation(animation_.GetBasicAnimationIndex(ANIM_LIST::Walk));
		}


		void BiteEnemy::PlayRun()
		{
			/* Run は未用意なので Walk に倒す。*/
			PlayWalk();
		}


		void BiteEnemy::PlayAttack()
		{
			/* 同じ番号だと再生し直さないので、吐くたびに最初からにする。*/
			playingAnimation_ = -1;

			/* ゲロ用の Bite.tka を再生する。*/
			PlayAnimation(animation_.GetBasicAnimationIndex(ANIM_LIST::Attack));
			vomitAnimStarted_ = true;
		}


		void BiteEnemy::PlayDeath()
		{
			/* 死亡演出用の値を初期化する。*/
			deathFadeTimer_ = 0.0f;
			modelAlpha_ = 1.0f;
			stModel_.SetAlpha(1.0f);

			/* 死亡時の演出用のアニメーションを再生する。*/
			deathAnimIndex_ = animation_.GetBasicAnimationIndex(ANIM_LIST::Death);
			playingAnimation_ = deathAnimIndex_;
			stModel_.PlayAnimation(deathAnimIndex_, ANIM_INTERPOLATE_TIME);
		}


		void BiteEnemy::BeginWander()
		{
			/* 徘徊はしない。*/
		}


		void BiteEnemy::ApplyDamage(int damage)
		{
			/* プールへの待機中はダメージを受けない。*/
			if (poolInactive_)
				return;

			/* HP を減らす。*/
			IEnemy::ApplyDamage(damage);

			/* 死亡していればノックバックしない。*/
			if (IsDead())
				return;

			/* 攻撃者（追跡対象）と反対方向へ下がる準備をする。*/
			if (target_ == nullptr)
				return;

			away_ = position_ - target_->GetPosition();
			away_.y = 0.0f;
			if (away_.Length() <= 0.0001f)
				return;

			/* 反対方向ベクトルを正規化して速度に変換する。*/
			away_.Normalize();
			knockBackSpeed_ = away_ * knockBackPower_;
			knockBackTimer_ = knockBackDuration_;
			knockBackPending_ = true;
			knockBackFinished_ = false;
		}


		bool BiteEnemy::IsKnockBackPending() const
		{
			/* ノックバック開始待ちか。*/
			return knockBackPending_;
		}


		bool BiteEnemy::IsKnockBackFinished() const
		{
			/* ノックバックが終了したか。*/
			return knockBackFinished_;
		}


		void BiteEnemy::BeginKnockBack()
		{
			/* 開始待ちを消費し、終了フラグを戻す。*/
			knockBackPending_ = false;
			knockBackFinished_ = false;

			/* タイマーが無ければ既定時間を入れる。*/
			if (knockBackTimer_ <= 0.0f)
				knockBackTimer_ = knockBackDuration_;
		}


		void BiteEnemy::ExecuteKnockBack()
		{
			/* 終了済みなら何もしない。*/
			if (knockBackFinished_)
				return;

			/* 後ずさりを進める。*/
			position_ = movement_.Execute(knockBackSpeed_, deltaTime_);
			knockBackTimer_ -= deltaTime_;

			/* 時間が切れたら終了事実を立てる。*/
			if (knockBackTimer_ <= 0.0f)
			{
				knockBackTimer_ = 0.0f;
				knockBackSpeed_ = Vector3::Zero;
				knockBackFinished_ = true;
			}
		}


		void BiteEnemy::ExecuteDeth()
		{
			/* すでに消えて居るなら何もしない。*/
			if (IsDeathFadeDone())
				return;

			/* 経過時間を更新する。*/
			UpdateDeathKnockback(movement_, position_, deltaTime_);
			deathFadeTimer_ += deltaTime_;

			/* 1 → 0 へ補完する。*/
			modelAlpha_ = CalcDeathFadeAlpha(deathFadeTimer_);
			stModel_.SetAlpha(modelAlpha_);

			/* フェード完了時(死亡演出)の処理。*/
			if (IsDeathFadeDone())
			{
				/* 透明度を設定する。*/
				stModel_.SetAlpha(0.0f);

				/* プール待機へ戻す。*/
				Deactivate();
			}
		}


		float BiteEnemy::CalcDeathFadeAlpha(float timer)
		{
			/* 前半は不透明のまま。*/
			if (timer < deathHoldDuration_)
				return 1.0f;

			/* 後半の演出の長さを計算する。*/
			deathFadeLength_ = deathFadeDuration_ - deathHoldDuration_;
			if (deathFadeLength_ <= 0.0f)
				return 0.0f;

			/* 後半になればなるほど速く消す。*/
			deathFadeTime_ = (timer - deathHoldDuration_) / deathFadeLength_;
			if (deathFadeTime_ < 0.0f)
				deathFadeTime_ = 0.0f;
			if (deathFadeTime_ > 1.0f)
				deathFadeTime_ = 1.0f;

			return 1.0f - (deathFadeTime_ * deathFadeTime_);
		}


		void BiteEnemy::EnsureCharacterModelLoaded()
		{
			if (characterModelReady_)
				return;
			InitCharacterModel();
			characterModelReady_ = true;
		}


		void BiteEnemy::Activate(const Vector3& pos, ICharacter* target)
		{
			/* 戦場で動かす。*/
			poolInactive_ = false;

			/* 初出場で初めてモデルを読む。*/
			EnsureCharacterModelLoaded();

			/* 呼び出し側から渡された位置・標的を使う。*/
			SetPosition(pos);
			SetTarget(target);

			/* HP を満タンに戻す。*/
			stCharacterStatus_.stHp_.iCurrentHP_ = stCharacterStatus_.stHp_.iMaxHP_;
			ResetCombatState();

			/* 表示と死亡演出用の値を復帰させる。*/
			modelAlpha_ = 1.0f;
			deathFadeTimer_ = 0.0f;
			stModel_.SetAlpha(1.0f);
			stModel_.SetCharacterScale(Vector3::One * 0.01f);

			/* 待機アニメ・待機ステートから始める。*/
			playingAnimation_ = -1;
			PlayIdle();
			pStateMachine_->ChangeState(new EnemyIdleState());
			transition_.SetCurrentState(EnEnemyState::Idle);

			/* 位置と向きをモデルへ反映する。*/
			ApplyModelTransform();
		}


		void BiteEnemy::Deactivate()
		{
			/* プール待機へ戻す。*/
			poolInactive_ = true;

			/* マップ外へ退散させる。*/
			SetPosition(POOL_PARK_POSITION);
			ApplyModelTransform();

			/* 演出用の値とフラグを初期化する。*/
			modelAlpha_ = 0.0f;
			deathFadeTimer_ = 0.0f;
			stModel_.SetAlpha(0.0f);

			/* ノックバック値を残さない。*/
			knockBackPending_ = false;
			knockBackFinished_ = false;

			/* 再生成用のステートを設定する。*/
			playingAnimation_ = -1;
			pStateMachine_->ChangeState(new EnemyIdleState());
			transition_.SetCurrentState(EnEnemyState::Idle);
		}


		bool BiteEnemy::IsTargetInMeleeRange()
		{
			/* 近接円以内なら true。*/
			if (GetDistanceToTarget() <= meleeRange_)
				return true;

			const bool bMelee = transition_.GetCurrentState() == EnEnemyState::Melee; // 近接攻撃が始まっているか。
			return target_ != nullptr && bMelee && target_->IsDodgingAttackInRange(position_, meleeRange_);
		}


		void BiteEnemy::PlayMelee()
		{
			/* 近接用の Attack.tka を再生する。*/
			PlayAnimation(animation_.GetBasicAnimationIndex(ANIM_LIST::Melee));
		}


		void BiteEnemy::AttackMelee()
		{
			/* 対象が無ければ攻撃しない。*/
			if (target_ == nullptr)
				return;

			/* 対象が死亡していれば攻撃しない。*/
			if (target_->IsDead())
				return;

			/* 対象の方向を向く。*/
			LookAtTarget();

			/* 攻撃間隔が残っているなら殴らない。*/
			if (attackTimer_ < attackInterval_)
				return;

			/* ダメージを与えてタイマーを戻す。*/
			target_->ApplyDamage(meleePower_);
			attackTimer_ = 0.0f;
		}
	}
}
