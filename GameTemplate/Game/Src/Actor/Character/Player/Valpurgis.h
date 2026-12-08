#pragma once

namespace nsApp::nsActor
{
	class IEnemy;
	class Player;

	//! ヴァルプルギスを装備したプレイヤーの固有アクションと戦闘効果を管理する。
	class Valpurgis
	{
	public:
		//! 初回取得として状態を初期化し、新規取得なら true を返す。
		bool Acquire();
		//! レリックのワールド座標を返す。
		static Vector3 GetRelicPosition();
		//! レリックの気配が届く半径（cm）を返す。
		static float GetRelicAuraRadius();
		//! レリックを取得できる半径（cm）を返す。
		static float GetRelicPickupRadius();
		//! レリックを取得するための長押し時間（秒）を返す。
		static float GetRelicHoldDuration();
		//! スライド、回避、解放を解除し、指定時は解放ゲージも消去する。
		void CancelActions(bool clearAwakeningGauge = false);
		//! 装備状態に合わせて時間制限、チャージ回復、瘴気を更新する。
		void Update(Player& player, float dt);
		//! 入力とアクションに応じた、このフレームの移動速度を返す。
		Vector3 Move(Player& player, const Vector3& normalVelocity, const Vector3& forward, bool hasMoveInput, float sprintBonus, float dt);
		//! 回避中の攻撃を無効化し、同じステップにつき一度だけ成功報酬を与える。
		bool TryDodge(Player& player);
		//! 回避開始地点が攻撃範囲に含まれていたかを調べる。
		bool WasInDodgeRange(const Vector3& origin, float radius) const;
		//! 撃破した敵を吹き飛ばし、スライドや解放の報酬と演出を処理する。
		void OnKill(Player& player, IEnemy& enemy, const Vector3& hitPoint, const Vector3& shotDirection);
		//! 解放と背面命中の倍率をダメージに反映する。
		int ApplyDamageBonus(IEnemy& enemy, const Vector3& from, int damage) const;
		//! 非致死の命中で敵を停止させる時間（秒）を返す。
		float GetHitStopDuration() const;
		//! スライドと解放のカメラ画角補正（ラジアン）を返す。
		float GetFovOffset() const;
		//! 実際に与えたダメージに基づいてHPを吸収し、解放ゲージを加算する。
		void OnHit(Player& player, IEnemy& enemy, int damageDealt);

		//! 装備状態や解放に応じた移動速度倍率を返す。
		float GetMoveSpeedScale() const;
		//! 集中射撃の発射間隔（秒）を返す。集中していないときは0。
		float GetFocusedFireInterval() const;
		//! 発射タイマーを進める速度の倍率を返す。
		float GetFireSpeedScale() const;
		//! 解放中の1発で命中できる敵の最大数を返す。
		int GetAwakenedMaxTargets() const;
		//! 集中射撃による弾の拡散倍率を返す。
		float GetFireSpreadScale() const;
		//! 集中射撃による反動倍率を返す。
		float GetFireRecoilScale() const;
		//! 画面に重ねる瘴気の濃さを返す。
		float GetMiasmaOverlay() const { return miasmaOverlay_; }
		//! 現在使えるスライドの残数を返す。
		int GetCharges() const { return charges_; }
		//! スライド残数の上限を返す。
		int GetMaxCharges() const;
		//! スライドの移動が続いているかを返す。
		bool IsSliding() const { return slideRemaining_ > 0.0f; }
		//! 現在のフレーム中にスライド移動を行ったかを返す。
		bool SlidThisFrame() const { return slidThisFrame_; }
		//! 現在のフレームで攻撃を回避できるかを返す。
		bool IsDodging() const { return dodgeRemaining_ > 0.0f || dodgedThisFrame_; }
		//! ジャスト回避の成功表示が有効かを返す。
		bool IsDodgeConfirmed() const { return dodgeFeedback_ > 0.0f; }
		//! 次のスライド1回分の回復進捗を返す。
		float GetChargeFraction() const;
		//! スライド後の集中射撃が続いているかを返す。
		bool IsFireFocused() const { return focusRemaining_ > 0.0f; }
		//! 解放や撃破などで瘴気が停止しているかを返す。
		bool IsMiasmaPaused() const { return IsAwakened() || miasmaPause_ > 0.0f; }
		//! 設定上で解放アクションが有効かを返す。
		bool IsAwakeningEnabled() const;
		//! ゲージが溜まり、解放できる状態かを返す。
		bool IsAwakeningReady() const;
		//! 現在のフレームで解放効果が有効かを返す。
		bool IsAwakened() const { return awakeningActiveThisFrame_; }
		//! 解放前のゲージ量を0〜1で返す。
		float GetAwakeningGauge() const { return awakeningGauge_; }
		//! 解放の残り時間（秒）を返す。
		float GetAwakeningRemaining() const { return static_cast<float>(awakeningRemaining_); }
		//! 解放中の残り時間を発動時の長さに対する割合で返す。
		float GetAwakeningTimeRatio() const;
		//! 取得直後の瘴気猶予の残り時間（秒）を返す。
		float GetGraceRemaining() const { return graceRemaining_; }

#ifdef ENABLE_DEBUG_COMMANDS
		//! ヴァルプルギスの調整設定を再読み込みする。
		static bool ReloadSettings();
		//! デバッグ用に瘴気によるHP減少の有効状態を切り替える。
		void ToggleMiasma();
#endif

	private:
		//! 指定方向へスライドを開始し、移動状態とHP消費を設定する。
		void StartSlide(Player& player, const Vector3& direction, float sprintBonus);
		//! 解放の発動、持続、ゲージ減衰を進め、このフレームの有効時間を返す。
		float UpdateAwakening(Player& player, float dt, bool equipped);
		//! 解放ゲージを加算し、満タンになったときに通知する。
		void AddAwakeningGauge(Player& player, float amount);
		//! 解放中のアクション報酬として残り時間と装填弾を補充する。
		void RewardAwakenedAction(Player& player, float seconds, int rounds);
		//! 端数を繰り越しながら、瘴気のHP下限までHPを消費する。
		void SpendHP(Player& player, float amount, float& fraction);
		//! 端数を繰り越しながら、最大HPまで回復する。
		void HealHP(Player& player, float amount);

		bool acquired_ = false; //! このプレイヤーが一度でもヴァルプルギスを取得したか。
		bool slidThisFrame_ = false; //! このフレームにスライド移動を行ったか。
		bool exhaustedAtSlideStart_ = false; //! スライド開始時に最後のチャージを消費したか。
		int charges_ = 0; //! 使用できるスライドの残数。
		float rechargeElapsed_ = 0.0f; //! 次のチャージ回復に向けた累積時間（秒）。
		Vector3 slideDirection_ = Vector3::Zero; //! スライド中に維持する進行方向。
		float slideSpeed_ = 0.0f; //! スライド開始時に決めた移動速度（cm/秒）。
		float slideRemaining_ = 0.0f; //! スライドによる強制移動の残り時間（秒）。
		float slideEndLag_ = 0.0f; //! チャージ切れのスライド後に入力が制限される残り時間（秒）。
		float slideBuffer_ = 0.0f; //! 先行入力したスライドの受付猶予（秒）。
		float carryRemaining_ = 0.0f; //! スライド終了後の慣性移動の残り時間（秒）。
		float focusRemaining_ = 0.0f; //! スライド後の集中射撃の残り時間（秒）。
		float dodgeRemaining_ = 0.0f; //! ジャスト回避の成功判定が有効な残り時間（秒）。
		float dodgeCooldown_ = 0.0f; //! 次のジャスト回避を始められるまでの残り時間（秒）。
		float dodgeFeedback_ = 0.0f; //! ジャスト回避の成功表示の残り時間（秒）。
		bool dodgeRewarded_ = false; //! 現在のステップでジャスト回避報酬を付与済みか。
		bool dodgedThisFrame_ = false; //! このフレームに回避移動を行ったか。
		Vector3 dodgeOrigin_ = Vector3::Zero; //! 攻撃範囲との照合に使う回避開始地点。
		Vector3 dodgeDirection_ = Vector3::Zero; //! 回避中に維持する進行方向。
		float killRechargeCooldown_ = 0.0f; //! 撃破でスライド残数の回復を再び得るまでの時間（秒）。
		float fovOffset_ = 0.0f; //! スライドと解放の基礎画角補正（度）。
		float killFovKickRemaining_ = 0.0f; //! 解放中の撃破で画角を瞬間的に広げる残り時間（秒）。
		float awakeningGauge_ = 0.0f; //! 解放前のゲージ量（0〜1）。
		float awakeningDecayDelay_ = 0.0f; //! ゲージの減衰開始までの残り時間（秒）。
		double awakeningRemaining_ = 0.0; //! 解放の残り時間（秒）。
		bool awakeningActiveThisFrame_ = false; //! このフレームで解放効果を適用するか。
		float miasmaPause_ = 0.0f; //! 撃破や回避で瘴気を止めている残り時間（秒）。
		float graceRemaining_ = 0.0f; //! 初回取得直後に瘴気でHPが減らない残り時間（秒）。
		float miasmaOverlay_ = 0.0f; //! HUDに渡す瘴気オーバーレイの濃さ。
		double timeSinceHit_ = 0.0; //! 吸収または回避後に瘴気ダメージが進んだ時間（秒）。
		double playTime_ = 0.0; //! 敵ごとのHP吸収制限に使う累積時間（秒）。
		float costFraction_ = 0.0f; //! スライドのHP消費で次回へ繰り越す端数。
		float drainFraction_ = 0.0f; //! 瘴気のHP消費で次回へ繰り越す端数。
		float healFraction_ = 0.0f; //! HP回復で次回へ繰り越す端数。
#ifdef ENABLE_DEBUG_COMMANDS
		bool debugMiasmaDisabled_ = false; //! デバッグで瘴気ダメージを無効にしているか。
#endif
	};
}
