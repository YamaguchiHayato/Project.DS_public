#pragma once
#include "Src/Actor/Character/ICharacter.h"
#include "Src/Actor/Character/Enemy/Transition/EnEnemyState.h"
#include "Src/StateMachine/StateMachine.h"
#include <algorithm>

namespace nsApp
{
	class CharacterMovement;
	namespace nsActor
	{
		/**
		 * @file   IEnemy.h
		 * @brief  敵が State / Transition に見せる共通の口。
		 * @details 具体種の差はここに出さない。
		 * @author Yamaguchi Hayato
		 * @date   2026/08/26
		 */
		class IEnemy : public ICharacter
		{
		public:
			/* デストラクタ。*/
			virtual ~IEnemy() = default;

			/**
			 * @brief 遷移樹に判定を依頼する。
			 * @return 切り替えたら true。
			 */
			virtual bool TryChangeState() = 0;

			/**
			 * @brief 現在のステート種別を遷移樹へ通知する。
			 * @param enState 入ったステート種別。
			 */
			virtual void NotifyEnemyState(EnEnemyState enState) = 0;

			/**
			 * @brief ステートマシーンを取得する。
			 * @return ステートマシーン（非所有）。
			 */
			virtual nsState::StateMachine<Actor>* GetStateMachine() = 0;

			/**
			 * @brief 対象が死亡しているか。
			 * @return 死亡していれば true。
			 */
			virtual bool IsTargetDead() const = 0;

			/**
			 * @brief アグロ円内か。
			 * @return 円内なら true。
			 */
			virtual bool IsTargetInAggroRange() = 0;

			/**
			 * @brief 攻撃範囲内か。
			 * @return 範囲内なら true。
			 */
			virtual bool IsTargetInAttackRange() = 0;

			/**
			 * @brief 視線が通っているか。
			 * @return 通っていれば true。
			 */
			virtual bool IsTargetVisible() const = 0;

			/**
			 * @brief 待機アニメを再生する。
			 */
			virtual void PlayIdle() = 0;

			/**
			 * @brief 歩きアニメを再生する。
			 */
			virtual void PlayWalk() = 0;

			/**
			 * @brief  徘徊を開始する。
			 */
			virtual void BeginWander() = 0;

			/**
			 * @brief 徘徊を1フレーム進める。
			 */
			virtual void ExecuteWander() = 0;

			/**
			 * @brief 徘徊が終了したか。
			 * @return 終わっていれば true。
			 */
			virtual bool IsWanderDone() const = 0;	

			/**
			 * @brief 待機時間が終わったか。
			 * @return 終わっていれば true。
			 */
			virtual bool IsIdleDone() const = 0 ;

			/**
			 * @brief 待機タイマーをリセットする。
			 */
			virtual void ResetIdleTimer() = 0;
			
			/**
			 * @brief 走りアニメを再生する。
			 */
			virtual void PlayRun() = 0;

			/**
			 * @brief 攻撃アニメを再生する。
			 */
			virtual void PlayAttack() = 0;

			/**
			 * @brief 近接攻撃アニメを再生する。
			 */
			virtual void PlayMelee() = 0;
			
			/**
			 * @brief 近接攻撃を実行する。
			 */
			virtual void AttackMelee() = 0;

			/**
			 * @brief 対象が近接攻撃範囲内か。
			 * @return 範囲内なら true。
			 */
			virtual bool IsTargetInMeleeRange() = 0;

			/**
			 * @brief 死亡演出を再生する。
			 */
			virtual void PlayDeath() = 0;

			/**
			 * @brief 対象へ移動する。
			 */
			virtual void MoveToTarget() = 0;

			/**
			 * @brief すぐ攻撃できる状態にする。
			 */
			virtual void ReadyAttack() = 0;

			/**
			 * @brief 対象を攻撃する。
			 */
			virtual void AttackTarget() = 0;

			/**
			 * @brief ノックバック開始待ちか。
			 * @return 待ちなら true。
			 */
			virtual bool IsKnockBackPending() const = 0;

			/**
			 * @brief ノックバックが終了したか。
			 * @return 終了していれば true。
			 */
			virtual bool IsKnockBackFinished() const = 0;

			/**
			 * @brief ノックバック開始時の準備をする。
			 */
			virtual void BeginKnockBack() = 0;

			/**
			 * @brief ノックバック移動を1フレーム進める。
			 */
			virtual void ExecuteKnockBack() = 0;

			/**
			 * @brief 死亡演出を進める。
			 */
			virtual void ExecuteDeth() = 0;

			/**
			 * @brief 死亡演出が終わったか。
			 * @return 終わっていれば true。
			 */
			virtual bool IsDeathFadeDone() const = 0;


		/* ObjectPool系の関数。*/
		public:
			/**
			 * @brief 敵を有効にする。
			 * @param vPos 位置。
			 * @param pTarget 対象。
			 */
			virtual void Activate(const Vector3& vPos, ICharacter* pTarget) = 0;

			/**
			 * @brief プール待機へ戻す。
			 * @details 倒した敵をプールへ還元する。
			 */
			virtual void Deactivate() = 0;

			/**
			 * @brief プール待機中か。
			 * @return 待機中なら true。
			 */
			virtual bool IsPoolInactive() const = 0;

			/**
			 * @brief 流血OFF時の被弾赤点滅を始める。
			 */
			virtual void NotifyHitFlash() = 0;

			/**
			 * @brief 被弾赤点滅を1フレーム進める。
			 * @param deltaTime 経過秒。
			 */
			virtual void UpdateHitFlash(float deltaTime) = 0;

			/**
			 * @brief 現在位置を設定する(突き飛ばしなど外部から動かす場合に使う)。
			 * @param vPosition 設定する位置。
			 */
			virtual void SetPosition(const Vector3& vPosition) = 0;
			//! 正面を向くワールド空間の方向ベクトルを返す。
			virtual Vector3 GetFacingDirection() const = 0;

			//! 撃破時にスライド残数を全回復する特殊敵かを返す。
			virtual bool IsSpecialEnemy() const { return false; }

			//! 被弾時に指定秒数だけこの敵の更新を止める。
			void StartHitStop(float duration) { hitStop_ = (std::max)(hitStop_, duration); }

			//! 着弾方向と飛距離を設定し、ヒットストップを解除する。
			void StartDeathKnockback(const Vector3& shotDirection, float distance);

			//! 指定時間内にこの敵から吸収できる残りHPを返し、消費する。
			float LimitLifeSteal(float amount, float cap, double now, float window);

		protected:
			//! 現在の死亡演出が吹き飛び付きかを返す。
			bool HasDeathKnockback() const { return deathKnockbackOffset_.Length() > 0.0f; }

			//! 吹き飛びの経過に応じたモデルの傾きを返す。
			Quaternion GetDeathKnockbackTilt() const;

			//! 減速しながら吹き飛び位置を更新する。
			void UpdateDeathKnockback(CharacterMovement& movement, Vector3& position, float dt);

			//! ヒットストップの残り時間を進め、このフレームの停止を判定する。
			bool IsHitStopped(float dt);

			//! プールから再利用する個体の吸収と被弾の状態を初期化する。
			void ResetCombatState();

		private:
			float hitStop_ = 0.0f; //! 被弾で敵の更新を止める残り時間（秒）。
			Vector3 deathKnockbackOffset_ = Vector3::Zero; //! 遮蔽物がなければ吹き飛ぶ水平変位（cm）。
			float deathKnockbackRemaining_ = 0.0f; //! 死亡時の吹き飛び移動の残り時間（秒）。
			double lifeStealWindowEnd_ = 0.0; //! この敵のHP吸収制限が解除される時刻（秒）。
			float lifeStealUsed_ = 0.0f; //! 現在の吸収制限期間に消費したHP量。
		};
	}
}
