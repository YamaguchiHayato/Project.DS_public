#pragma once

#include "Src/Actor/Character/Enemy/IEnemy.h"
#include "Src/Actor/Character/Common/CharacterMovement.h"
#include "Src/Actor/Character/Common/CharacterAnimation.h"
#include "Src/Actor/Character/Enemy/Transition/EnemyTransition.h"
#include "Src/System/RayTest/SightCheck.h"
#include "Src/Data/EnemyStatus.h"
#include "EnemyHitFlash.h"

namespace nsApp
{
	namespace nsActor
	{
		/**
		 * @file   BiteEnemy.h
		 * @brief  吐しゃ物ゾンビ。Bite フォルダの Idle / Walk / Bite / Attack / Death を使う。
		 * @details Attack でゲロ、Melee で近接。吐しゃ物は Bite.tka のあと BileGlob を出す。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/10
		 */
		class BiteEnemy : public IEnemy
		{
		public:
			/* コンストラクタとデストラクタ。*/
			BiteEnemy() = default;
			virtual ~BiteEnemy() = default;


		public:
			/* ライフサイクル。*/
			/**
			 * @brief 初期化処理。
			 * @return 初期化に成功したら true。
			 */
			bool Start() override;

			/**
			 * @brief 更新処理。
			 */
			void Update() override;

			/**
			 * @brief 描画処理。
			 * @param rc レンダリングコンテキスト。
			 */
			void Render(RenderContext& rc) override;


		public:
			/**
			 * @brief プールから出して戦場に出す。
			 * @param pos 出現位置。
			 * @param target 追跡対象。
			 */
			void Activate(const Vector3& pos, ICharacter* target) override;

			/**
			 * @brief プール待機へ戻す。
			 */
			void Deactivate() override;
			//! 現在の姿勢から正面の方向ベクトルを求める。
			Vector3 GetFacingDirection() const override;
			//! 撃破時に特殊敵としてスライド残数を全回復する。
			bool IsSpecialEnemy() const override { return true; }

			/**
			 * @brief プール待機中か。
			 * @return 待機中なら true。
			 */
			bool IsPoolInactive() const override
			{
				/* プール待機中なら true。*/
				return poolInactive_;
			}

			/**
			 * @brief 流血OFF時の被弾赤点滅を始める。
			 * @details 流血効果がオフのとき、敵が被弾したときに赤い点滅を表示する。
			 */
			void NotifyHitFlash() override { hitFlash_.Notify(); }

			/**
			 * @brief 被弾赤点滅を1フレーム進める。
			 */
			void UpdateHitFlash(float deltaTime) override { hitFlash_.Update(stModel_, deltaTime); }


		public:
			/**
			 * @brief Idle.tka を再生する。
			 */
			void PlayIdle() override;

			/**
			 * @brief Walk.tka を再生する。
			 */
			void PlayWalk() override;

			/**
			 * @brief 徘徊を開始する。
			 */
			void BeginWander() override;

			/**
			 * @brief 徘徊はしない。IEnemy 互換の空実装。
			 */
			void ExecuteWander() override
			{
				/* 徘徊はしない。*/
			}

			/**
			 * @brief 待機完了で徘徊へ行かない。常に false。
			 * @return 常に false。
			 */
			bool IsIdleDone() const override
			{
				/* 徘徊へ移らない。*/
				return false;
			}

			/**
			 * @brief 徘徊しないので常に終わっている扱い。
			 * @return 常に true。
			 */
			bool IsWanderDone() const override
			{
				/* 徘徊しないので終わっている扱いにする。*/
				return true;
			}

			/**
			 * @brief Idle タイマーは使わないが、Enter 用に残す。
			 */
			void ResetIdleTimer() override
			{
				/* Idle ステートに入った際、カウントする。*/
				idleTimer_ = 0.0f;
			}

			/**
			 * @brief Run は未用意。Walk に倒す。
			 */
			void PlayRun() override;

			/**
			 * @brief Bite.tka を再生する（ゲロ）。
			 */
			void PlayAttack() override;

			/**
			 * @brief Attack.tka を再生する（近接）。
			 */
			void PlayMelee() override;

			/**
			 * @brief Death.tka を再生する。
			 */
			void PlayDeath() override;

			/**
			 * @brief ダメージを与え、ノックバック要求を立てる。
			 * @param damage ダメージ量。
			 */
			void ApplyDamage(int damage) override;

			/**
			 * @brief ノックバック開始待ちか。
			 * @return 待ちなら true。
			 */
			bool IsKnockBackPending() const override;

			/**
			 * @brief ノックバックが終了したか。
			 * @return 終了していれば true。
			 */
			bool IsKnockBackFinished() const override;

			/**
			 * @brief 近接円に入っているか。
			 * @return 入っていれば true。
			 */
			bool IsTargetInMeleeRange() override;

			/**
			 * @brief 近接で対象を殴る。
			 */
			void AttackMelee() override;

			/**
			 * @brief ノックバック開始時の準備をする。Hit アニメは未用意。
			 */
			void BeginKnockBack() override;

			/**
			 * @brief ノックバック移動を1フレーム進める。
			 */
			void ExecuteKnockBack() override;


		public:
			/**
			 * @brief 現在位置を取得する。
			 * @return 現在位置。
			 */
			Vector3& GetPosition() override
			{
				/* 現在位置を返す。*/
				return position_;
			}

			/**
			 * @brief 現在位置を設定する。
			 * @details 移動処理側の座標にも反映しないと、次のフレームで元に戻る。
			 * @param pos 設定する位置。
			 */
			void SetPosition(const Vector3& pos) override
			{
				/* 自分と移動処理の両方へ位置を書く。*/
				position_ = pos;
				movement_.SetPosition(position_);
			}

			/**
			 * @brief 追跡対象を設定する。
			 * @param target 追跡対象。
			 */
			inline void SetTarget(ICharacter* target)
			{
				/* 追跡対象を受け取る。*/
				target_ = target;
			}

			/**
			 * @brief 追跡対象が死亡しているか。
			 * @return 対象がいない、または死亡していれば true。
			 */
			inline bool IsTargetDead() const override
			{
				/* 対象が無ければ死亡扱い。*/
				if (target_ == nullptr)
					return true;

				/* 対象の死亡フラグを返す。*/
				return target_->IsDead();
			}

			/**
			 * @brief すぐに吐ける状態にする。
			 */
			inline void ReadyAttack() override
			{
				/* 攻撃間隔を満たした扱いにする。*/
				attackTimer_ = attackInterval_;
			}

			/**
			 * @brief 追跡対象までの距離を取得する。
			 * @return 追跡対象までの距離。
			 */
			float GetDistanceToTarget();

			/**
			 * @brief アグロ円内に対象がいるか。
			 * @return 円内なら true。
			 */
			bool IsTargetInAggroRange() override;

			/**
			 * @brief 吐く距離に入っているか。
			 * @return 入っていれば true。
			 */
			bool IsTargetInAttackRange() override;

			/**
			 * @brief 対象が視線上にいるか。
			 * @return 視線が通っていれば true。
			 */
			bool IsTargetVisible() const override;

			/**
			 * @brief 遷移樹に判定を依頼する。
			 * @return ステートを切り替えたら true。
			 */
			bool TryChangeState() override;

			/**
			 * @brief 現在のステート種別を遷移樹へ通知する。
			 * @param state 入ったステート種別。
			 */
			void NotifyEnemyState(EnEnemyState state) override;

			/**
			 * @brief ステートマシーンを取得する。
			 * @return ステートマシーン（非所有）。
			 */
			nsState::StateMachine<Actor>* GetStateMachine() override;

			/**
			 * @brief 追跡対象へ移動する。吐く距離内なら止まる。
			 */
			void MoveToTarget() override;

			/**
			 * @brief ゲロを吐く。近接は AttackMelee。
			 */
			void AttackTarget() override;

			/**
			 * @brief 死亡ステートの処理を実行する。
			 */
			void ExecuteDeth() override;

			/**
			 * @brief 死亡フェードが終わったか。
			 * @return 終わっていれば true。
			 */
			bool IsDeathFadeDone() const override
			{
				/* α値が 0 以下ならフェード完了。*/
				return modelAlpha_ <= 0.0f;
			}

			/**
			 * @brief 位置をモデルへ反映する。
			 */
			void ApplyModelTransform();


		private:
			/**
			 * @brief CharacterAnimBank 経由でアニメを読み、CharacterModel をロードする。
			 */
			void InitCharacterModel();

			/**
			 * @brief モデル未読込なら InitCharacterModel する（プール遅延ロード用）。
			 */
			void EnsureCharacterModelLoaded();

			/**
			 * @brief 対象への水平ベクトルを更新する。
			 */
			void UpdateToTargetVector();

			/**
			 * @brief 対象の方向を向く。
			 */
			void LookAtTarget();

			/**
			 * @brief アニメーションを再生する。
			 * @param animationNumber 再生するアニメーション番号。
			 */
			void PlayAnimation(int animationNumber);

			/**
			 * @brief 死亡演出の経過時間から、表示用のα値を求める。
			 * @param timer 死亡からの経過秒数。
			 * @return 表示用のα値。
			 */
			float CalcDeathFadeAlpha(float timer);


		private:
			EnemyTransition transition_; //! ステート遷移。
			CharacterMovement movement_; //! 移動処理。
			CharacterAnimation animation_; //! Bite 用アニメーション。
			nsSystem::SightCheck sightCheck_; //! 視線判定。
			nsData::EnemyStatus status_; //! TSV の Bite 行。
			ICharacter* target_ = nullptr; //! 追跡対象。
			Vector3 position_ = { 0.0f, 0.0f, 500.0f }; //! 現在位置。
			Vector3 toTarget_ = Vector3::Zero; //! 対象への水平ベクトル。
			Vector3 mouthPosition_ = Vector3::Zero; //! 吐く位置。
			Vector3 spitForward_ = Vector3::Zero; //! 吐く水平方向。
			Vector3 spitVelocity_ = Vector3::Zero; //! 玉の初速。
			Vector3 knockBackSpeed_ = Vector3::Zero; //! ノックバック速度。
			Vector3 away_ = Vector3::Zero; //! ノックバック方向。
			mutable Vector3 eyeFrom_ = Vector3::Zero; //! 視線の始点。
			mutable Vector3 eyeTo_ = Vector3::Zero; //! 視線の終点。
			Quaternion look_ = Quaternion::Identity; //! 対象方向の回転。
			EnEnemyState currentState_ = EnEnemyState::Idle; //! Update で見る今の節。
			float attackInterval_ = 2.0f; //! 吐く間隔(秒)。
			float attackTimer_ = 0.0f; //! 攻撃タイマー。
			float mouthHeight_ = 110.0f; //! 口の高さ(cm)。
			float mouthForward_ = 40.0f; //! 口から前へ出す距離(cm)。
			float spitSpeed_ = 500.0f; //! 吐く前方速度。
			float spitUpSpeed_ = 150.0f; //! 吐く上方向速度。
			float meleeRange_ = 80.0f; //! 近接円(cm)。
			float knockBackTimer_ = 0.0f; //! ノックバック残り時間（秒）。
			float knockBackDuration_ = 0.15f; //! ノックバック時間。
			float knockBackPower_ = 200.0f; //! ノックバック初速（秒速）。
			float idleTimer_ = 0.0f; //! Idle Enter 用。
			float deathFadeDuration_ = 1.5f; //! 死亡演出全体の長さ（秒）。
			float deathHoldDuration_ = 0.3f; //! 最初に不透明のまま見せる時間（秒）。
			float deathFadeTimer_ = 0.0f; //! 死亡演出経過時間（秒）。
			float deathFadeLength_ = 0.0f; //! 死亡フェード後半の長さ。
			float deathFadeTime_ = 0.0f; //! 死亡フェード後半の正規化時間。
			float modelAlpha_ = 1.0f; //! 表示用のα値。
			float deltaTime_ = 0.0f; //! 今フレームの経過時間（秒）。
			int playingAnimation_ = -1; //! 再生中のアニメーション番号。
			int meleePower_ = 10; //! 近接のダメージ。
			int deathAnimIndex_ = -1; //! 死亡アニメの番号。
			bool knockBackPending_ = false; //! ノックバック開始待ち。
			bool knockBackFinished_ = false; //! ノックバック終了。
			bool poolInactive_ = true; //! プール待機中か。
			bool characterModelReady_ = false; //! InitCharacterModel 済みか。
			bool vomitAnimStarted_ = false; //! 吐くモーションを再生したか。
			EnemyHitFlash hitFlash_;	//! 流血OFF時の赤点滅。
		};
	}
}