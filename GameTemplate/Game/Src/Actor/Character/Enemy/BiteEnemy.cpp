#include "stdafx.h"
#include "BiteEnemy.h"
#include "BileGlob.h"
#include "Src/Actor/Character/Enemy/State/EnemyIdleState.h"
#include "Src/System/GamePause.h"
#include "Src/Data/EnemyStatusTable.h"

namespace
{
	const float ANIM_INTERPOLATE_TIME = 0.2f; //! アニメ切替の補間時間。
	const Vector3 POOL_PARK_POSITION = { 0.0f, -100000.0f, 0.0f }; //! プール待機中の退避先。どの射程も届かない位置。
}

namespace nsApp
{
	namespace nsActor
	{
#define TYPE_BITE CharacterModelType::Bite


		void BiteEnemy::InitCharacterModel()
		{
			/* モデルの種類をセットする。*/
			stAnimation_.Initialize(TYPE_BITE);

			/* Bite フォルダの Idle / Bite / Death を読む。*/
			stAnimation_.LoadAnimation();

			/* モデルとアニメクリップを結びつける。*/
			stModel_.LoadCharacterModel(TYPE_BITE, stAnimation_.GetAnimatiocClip(), stAnimation_.GetAnimationClips());

			/* 生成直後は小さくしておき、Start の終わりで等倍に戻す。*/
			stModel_.SetCharacterScale(Vector3::One);

			/* 初期座標をセットする。*/
			stModel_.SetPosition(vPosition_);
			stMovement_.SetGravityEnabled(true);
			stModel_.Update();

			/* 初期のアニメーションをセットする。*/
			iPlayingAnimation_ = -1;
			PlayIdle();
		}


		bool BiteEnemy::Start()
		{
			/* カプセルで壁（PhysicsStaticObject）と当たる。*/
			stMovement_.Init(20.0f, 145.0f, vPosition_);

			/* 視線判定の目の高さを設定する。*/
			stSightCheck_.SetEyeHeight(130.0f);

			/* TSV の Bile 行から体力などを取る。*/
			stStatus_ = nsData::EnemyStatusTable::Get(nsActor::EnEnemyType::Bite);
			stCharacterStatus_.stHp_.iMaxHP_ = stStatus_.iMaxHp_;
			stCharacterStatus_.stHp_.iCurrentHP_ = stStatus_.iMaxHp_;

			/* 本番モデルとアニメーションをロードする。*/
			InitCharacterModel();

			/* 待機アニメから開始する。*/
			PlayIdle();

			/* 遷移樹を所有者に結び、共通の枝を組む。*/
			stTransition_.Bind(this);
			stTransition_.BuildCommonTree();

			/* 最初は待機ステートから始める。*/
			pStateMachine_->ChangeState(new EnemyIdleState());
			stTransition_.SetCurrentState(EnEnemyState::Idle);
			stModel_.SetCharacterScale(Vector3::One);

			/* プール待機状態にする。*/
			if (bPoolInactive_)
			{
				Deactivate();
			}
			else
			{
				fModelAlpha_ = 1.0f;
				stModel_.SetAlpha(fModelAlpha_);
				ApplyModelTransform();
			}

			return true;
		}


		void BiteEnemy::Update()
		{
			/* プールで待機中は更新しない。*/
			if (bPoolInactive_)
				return;

			/* ポーズ中は動かさない。*/
			if (nsSystem::IsGamePaused())
				return;

			/* 死亡以外は吐くタイマーを進める。*/
			if (stTransition_.GetCurrentState() != EnEnemyState::Death)
			{
				fAttackTimer_ += g_gameTime->GetFrameDeltaTime();
				stModel_.SetCharacterScale(Vector3::One * 0.01f);
			}

			/* ステートマシーンを更新する。*/
			ICharacter::Update();

			/* 待機・攻撃中は入力ゼロで重力だけ掛ける。追跡移動は MoveToTarget 側。*/
			const EnEnemyState enState = stTransition_.GetCurrentState();
			if (enState == EnEnemyState::Idle || enState == EnEnemyState::Wander || enState == EnEnemyState::Attack)
				vPosition_ = stMovement_.Execute(Vector3::Zero, g_gameTime->GetFrameDeltaTime());

			/* 死亡中以外は等倍のままにする。*/
			if (stTransition_.GetCurrentState() != EnEnemyState::Death)
				stModel_.SetCharacterScale(Vector3::One);

			/* 重力を付与する。*/
			stMovement_.SetGravityEnabled(true);

			/* 位置をモデルへ反映する。*/
			ApplyModelTransform();
		}


		void BiteEnemy::Render(RenderContext& rc)
		{
			/* プールで待機中は描画しない。*/
			if (bPoolInactive_)
				return;

			/* ICharacter::stModel_ を描画する。*/
			ICharacter::Render(rc);
		}


		void BiteEnemy::UpdateToTargetVector()
		{
			/* 対象が無ければゼロベクトルにする。*/
			if (pTarget_ == nullptr)
			{
				vToTarget_ = Vector3::Zero;
				return;
			}

			/* 高さは無視した対象へのベクトルを作る。*/
			vToTarget_ = pTarget_->GetPosition() - vPosition_;
			vToTarget_.y = 0.0f;
		}


		float BiteEnemy::GetDistanceToTarget()
		{
			/* 対象へのベクトルを更新して長さを返す。*/
			UpdateToTargetVector();
			return vToTarget_.Length();
		}


		bool BiteEnemy::IsTargetInAggroRange()
		{
			/* アグロ円以内なら true。*/
			return GetDistanceToTarget() <= stStatus_.fAggroRange_;
		}


		bool BiteEnemy::IsTargetInAttackRange()
		{
			/* 吐く距離以内なら true。*/
			return GetDistanceToTarget() <= stStatus_.fAttackRange_;
		}


		Vector3 BiteEnemy::MakeEyePosition(const Vector3& vPos) const
		{
			/* 目の高さの座標を作る。*/
			Vector3 vEye = vPos;
			vEye.y += stSightCheck_.GetEyeHeight();
			return vEye;
		}


		bool BiteEnemy::IsTargetVisible() const
		{
			/* 対象が無ければ視線は通らない。*/
			if (pTarget_ == nullptr)
				return false;

			/* 対象の目の高さまでの視線が通っていれば true。*/
			return stSightCheck_.HasClearSight(MakeEyePosition(vPosition_), MakeEyePosition(pTarget_->GetPosition()));
		}


		bool BiteEnemy::TryChangeState()
		{
			/* 遷移の判断は Transition に任せる。*/
			return stTransition_.TryChangeState();
		}


		void BiteEnemy::NotifyEnemyState(EnEnemyState enState)
		{
			/* 樹の「今の節」を State の Enter と揃える。*/
			stTransition_.SetCurrentState(enState);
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
			if (vToTarget_.Length() <= 0.0f)
				return;

			/* 対象の方向を向く。*/
			qLook_.SetRotationY(atan2f(vToTarget_.x, vToTarget_.z));
			stModel_.SettRotation(qLook_);
		}


		void BiteEnemy::MoveToTarget()
		{
			/* 対象が無ければ動かない。*/
			if (pTarget_ == nullptr)
				return;

			/* 対象の方向を向く。*/
			LookAtTarget();

			/* 吐く距離内ならその場にとどめる。*/
			if (IsTargetInAttackRange())
			{
				vPosition_ = stMovement_.Execute(Vector3::Zero, g_gameTime->GetFrameDeltaTime());
				return;
			}

			/* 目標へ向かう移動計算は CharacterMovement に一任する。*/
			vPosition_ = stMovement_.MoveToward(pTarget_->GetPosition(), stStatus_.fChaseSpeed_, g_gameTime->GetFrameDeltaTime());
		}


		void BiteEnemy::AttackTarget()
		{
			/* 対象が無ければ吐かない。*/
			if (pTarget_ == nullptr || pTarget_->IsDead())
				return;

			/* 対象の方向を向く。*/
			LookAtTarget();

			/* 吐く間隔が残っているなら出さない。*/
			if (fAttackTimer_ < fAttackInterval_)
				return;

			/* 口元から少し前へ出す。自分のカプセルにレイが当たらないようにする。*/
			Vector3 vMouth = vPosition_;
			vMouth.y += 110.0f;
			Vector3 vForward = Vector3::Front;
			qLook_.Apply(vForward);
			vMouth += vForward * 40.0f;

			/* 少し山なりに飛ばす。*/
			Vector3 vVelocity = vForward * 500.0f;
			vVelocity.y += 150.0f;

			BileGlob* pGlob = NewGO<BileGlob>(0, "bileGlob");
			pGlob->Setup(vMouth, vVelocity, pTarget_);

			/* 次の吐くまで待つ。*/
			fAttackTimer_ = 0.0f;
		}


		void BiteEnemy::ApplyModelTransform()
		{
			/* 位置と向きをモデルへ反映する。*/
			stModel_.SetPosition(vPosition_);
			stModel_.SettRotation(qLook_);
			stModel_.Update();
		}


		void BiteEnemy::PlayAnimation(int iAnimationNumber)
		{
			/* 同じアニメなら再生し直さない。*/
			if (iPlayingAnimation_ == iAnimationNumber)
				return;

			/* 指定アニメを再生する。*/
			iPlayingAnimation_ = iAnimationNumber;
			stModel_.PlayAnimation(iAnimationNumber, ANIM_INTERPOLATE_TIME);
		}


		void BiteEnemy::PlayIdle()
		{
			/* Idle.tka を再生する。*/
			PlayAnimation(stAnimation_.GetBasicAnimationIndex(ANIM_LIST::Idle));
		}


		void BiteEnemy::PlayWalk()
		{
			/* 再生したいアニメーションの種類を指定する。*/
			PlayAnimation(stAnimation_.GetBasicAnimationIndex(ANIM_LIST::Walk));
		}


		void BiteEnemy::PlayRun()
		{
			/* Run も未用意。Chase から呼ばれるので Idle に倒す。*/
			PlayWalk();
		}


		void BiteEnemy::PlayAttack()
		{
			/* Bite.tka を再生する（Attack エントリ）。*/
			PlayAnimation(stAnimation_.GetBasicAnimationIndex(ANIM_LIST::Attack));
		}


		void BiteEnemy::PlayDeath()
		{
			/* 死亡演出用の値を初期化する。*/
			fDeathFadeTimer_ = 0.0f;
			fModelAlpha_ = 1.0f;
			stModel_.SetAlpha(1.0f);

			/* Death.tka を再生する。*/
			const int iDeath = stAnimation_.GetBasicAnimationIndex(ANIM_LIST::Death);
			iPlayingAnimation_ = iDeath;
			stModel_.PlayAnimation(iDeath, ANIM_INTERPOLATE_TIME);
		}


		void BiteEnemy::BeginWander()
		{
			/* 徘徊はしない。*/
		}


		void BiteEnemy::ApplyDamage(int iDamage)
		{
			/* プールへの待機中はダメージを受けない。*/
			if (bPoolInactive_)
				return;

			/* HP を減らす。*/
			IEnemy::ApplyDamage(iDamage);

			/* 死亡していればノックバックしない。*/
			if (IsDead())
				return;

			/* 攻撃者（追跡対象）と反対方向へ下がる準備をする。*/
			if (pTarget_ == nullptr)
				return;

			vAway_ = vPosition_ - pTarget_->GetPosition();
			vAway_.y = 0.0f;
			if (vAway_.Length() <= 0.0001f)
				return;

			vAway_.Normalize();
			vKnockBackSpeed_ = vAway_ * fKnockBackPower_;
			fKnockBackTimer_ = fKnockBackDuration_;
			bKnockBackPending_ = true;
			bKnockBackFinished_ = false;
		}


		bool BiteEnemy::IsKnockBackPending() const
		{
			return bKnockBackPending_;
		}


		bool BiteEnemy::IsKnockBackFinished() const
		{
			return bKnockBackFinished_;
		}


		void BiteEnemy::BeginKnockBack()
		{
			/* 開始待ちを消費し、終了フラグを戻す。*/
			bKnockBackPending_ = false;
			bKnockBackFinished_ = false;

			/* Hit アニメは未用意。姿勢はそのまま後ずさりする。*/
			if (fKnockBackTimer_ <= 0.0f)
				fKnockBackTimer_ = fKnockBackDuration_;
		}


		void BiteEnemy::ExecuteKnockBack()
		{
			/* 終了済みなら何もしない。*/
			if (bKnockBackFinished_)
				return;

			const float fDeltaTime = g_gameTime->GetFrameDeltaTime();

			/* 後ずさりを進める。*/
			vPosition_ = stMovement_.Execute(vKnockBackSpeed_, fDeltaTime);
			fKnockBackTimer_ -= fDeltaTime;

			/* 時間が切れたら終了事実を立てる。*/
			if (fKnockBackTimer_ <= 0.0f)
			{
				fKnockBackTimer_ = 0.0f;
				vKnockBackSpeed_ = Vector3::Zero;
				bKnockBackFinished_ = true;
			}
		}


		void BiteEnemy::ExecuteDeth()
		{
			/* すでに消えているなら何もしない。*/
			if (IsDeathFadeDone())
				return;

			/* 経過時間を更新する。*/
			fDeathFadeTimer_ += g_gameTime->GetFrameDeltaTime();

			/* 1 → 0 へ線形補完する。*/
			fModelAlpha_ = CalcDeathFadeAlpha(fDeathFadeTimer_);
			stModel_.SetAlpha(fModelAlpha_);

			/* フェード完了時はプールへ戻す。*/
			if (IsDeathFadeDone())
			{
				stModel_.SetAlpha(0.0f);
				Deactivate();
			}
		}


		float BiteEnemy::CalcDeathFadeAlpha(float fTimer) const
		{
			/* 前半は不透明のまま。*/
			if (fTimer < fDeathHoldDuration_)
				return 1.0f;

			/* 後半の演出の長さを計算する。*/
			const auto fFadeLen = fDeathFadeDuration_ - fDeathHoldDuration_;
			if (fFadeLen <= 0.0f)
				return 0.0f;

			auto fTime = (fTimer - fDeathHoldDuration_) / fFadeLen;
			fTime = std::clamp<float>(fTime, 0.0f, 1.0f);

			/* 後半になればなるほど速く消す。*/
			return 1.0f - (fTime * fTime);
		}


		void BiteEnemy::Activate(const Vector3& vPos, ICharacter* pTarget)
		{
			/* 戦場で動かす。*/
			bPoolInactive_ = false;

			/* 呼び出し側から渡された位置・標的を使う。*/
			SetPosition(vPos);
			SetTarget(pTarget);

			/* HP を満タンに戻す。*/
			stCharacterStatus_.stHp_.iCurrentHP_ = stCharacterStatus_.stHp_.iMaxHP_;

			/* 表示と死亡演出用の値を復帰させる。*/
			fModelAlpha_ = 1.0f;
			fDeathFadeTimer_ = 0.0f;
			stModel_.SetAlpha(1.0f);
			stModel_.SetCharacterScale(Vector3::One * 0.01f);

			/* 待機アニメ・待機ステートから始める。*/
			iPlayingAnimation_ = -1;
			PlayIdle();
			pStateMachine_->ChangeState(new EnemyIdleState());
			stTransition_.SetCurrentState(EnEnemyState::Idle);

			/* 位置と向きをモデルへ反映する。*/
			ApplyModelTransform();
		}


		void BiteEnemy::Deactivate()
		{
			/* プール待機へ戻す。*/
			bPoolInactive_ = true;

			/* マップ外へ退散させる。*/
			SetPosition(POOL_PARK_POSITION);
			ApplyModelTransform();

			/* 演出用の値とフラグを初期化する。*/
			fModelAlpha_ = 0.0f;
			fDeathFadeTimer_ = 0.0f;
			stModel_.SetAlpha(0.0f);

			/* ノックバック値を残さない。*/
			bKnockBackPending_ = false;
			bKnockBackFinished_ = false;

			/* 再生成用のステートを設定する。*/
			iPlayingAnimation_ = -1;
			pStateMachine_->ChangeState(new EnemyIdleState());
			stTransition_.SetCurrentState(EnEnemyState::Idle);
		}
	}
}