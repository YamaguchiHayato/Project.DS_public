#include "stdafx.h"
#include "Valpurgis.h"
#include "Player.h"
#include "Src/Actor/Character/Enemy/IEnemy.h"
#include "Src/Data/ParameterFile.h"
#include <algorithm>
#include <cmath>

namespace
{
	constexpr float TIMER_EPSILON = 0.000001f; // タイマーの丸め誤差を残り時間と見なさないための閾値。
	constexpr float KILL_FOV_KICK_DURATION = 0.13f; // 解放中の撃破で画角を一時的に広げる時間（秒）。

	//! JSONから読み込む調整値と、欠損時に使う既定値。
	struct Tuning
	{
		float moveSpeedScale = 1.2f; //! ヴァルプルギス装備中の移動速度倍率。
		int maxCharges = 4; //! 保持できるスライドの最大回数。
		float slideDuration = 0.25f; //! スライドによる強制移動の時間（秒）。
		float slideDistance = 400.0f; //! スライド単体の移動距離（cm）。
		float rechargeTime = 1.5f; //! スライド1回分の回復にかかる時間（秒）。
		float slideCost = 0.04f; //! 1回のスライドで消費する最大HPの割合。
		float exitSpeedKeep = 0.6f; //! スライド終了時に引き継ぐ速度の割合。
		float carryTime = 0.4f; //! スライド後に残った速度が減衰する時間（秒）。
		float slideEndLag = 0.3f; //! チャージ切れのスライド後に入力が制限される時間（秒）。
		float inputBuffer = 0.08f; //! スライド入力を次に使えるまで保持する時間（秒）。
		float postSlideFocusDuration = 1.2f; //! 集中射撃が続く最大時間（秒）。
		float postSlideFireInterval = 0.08f; //! 集中射撃中の発射間隔（秒）。
		float postSlideSpreadScale = 0.28f; //! 集中射撃中の弾の拡散倍率。
		float postSlideRecoilScale = 0.30f; //! 集中射撃中の反動倍率。
		float dodgeTime = 0.2f; //! 回避移動と成功判定が続く時間（秒）。
		float dodgeDistance = 180.0f; //! 回避1回の移動距離（cm）。
		float dodgeHeal = 0.05f; //! ジャスト回避成功時に回復する最大HPの割合。
		float dodgeCooldown = 0.5f; //! 回避終了後に次の回避を始められない時間（秒）。
		float miasmaPause = 2.0f; //! ジャスト回避成功時に瘴気を止める時間（秒）。
		float commonKillCharges = 0.5f; //! 通常敵の撃破で回復するスライド回数。
		float killRechargeCooldown = 1.0f; //! 撃破によるスライド回復の最短間隔（秒）。
		float killMiasmaPause = 1.0f; //! 敵を倒したときに瘴気を止める時間（秒）。
		float rearDamageBonus = 0.2f; //! 背面命中時に上乗せするダメージ倍率の増分。
		float rearDot = -0.5f; //! 背面命中と判定する方向ベクトルの内積の上限。
		float hitStop = 0.04f; //! 非致死の命中で敵を止める時間（秒）。
		float slideFovDegrees = 10.0f; //! スライド中に広げる画角（度）。
		float fovBlendRate = 16.0f; //! 画角が目標値へ近づく速さ。
		float killKnockback = 60.0f; //! 通常状態で敵を倒したときの吹き飛び距離（cm）。
		float awakenedKillKnockback = 145.0f; //! 解放中に敵を倒したときの吹き飛び距離（cm）。
		float awakenedKillFovDegrees = 2.2f; //! 解放中の撃破で一瞬広げる画角（度）。
		Vector3 relicPosition = { -2400.0f, -120.0f, -13200.0f }; //! レリックの配置座標。
		float relicAuraRadius = 1200.0f; //! レリックの気配が届く半径（cm）。
		float relicPickupRadius = 200.0f; //! レリックを取得できる半径（cm）。
		float relicHoldTime = 1.5f; //! レリックの取得に必要な長押し時間（秒）。
		float baseDrain = 0.02f; //! 瘴気が1秒で消費する最大HPの基本割合。
		float rampStart = 5.0f; //! 瘴気のHP消費量が増え始めるまでの時間（秒）。
		float rampPerSecond = 0.01f; //! 瘴気による1秒あたりのHP消費割合の増分。
		float maxDrain = 0.08f; //! 瘴気が1秒で消費する最大HPの割合の上限。
		int hpFloor = 1; //! 瘴気とスライドによるHP消費の下限。
		float graceTime = 30.0f; //! 初回取得後に瘴気ダメージが始まるまでの時間（秒）。
		float miasmaOverlay = 0.14f; //! 瘴気の影響を受けているときの画面効果の濃さ。
		float absorbRate = 0.1f; //! 通常時に実際のダメージから吸収するHPの割合。
		float lowHpThreshold = 0.2f; //! HP吸収に低体力補正を適用する最大HP比率。
		float lowHpMultiplier = 1.5f; //! 低体力時に適用するHP吸収倍率。
		float perHitCap = 10.0f; //! 命中1回で吸収できるHPの上限。
		float perEnemyCap = 15.0f; //! 制限期間に同じ敵から吸収できるHPの上限。
		float perEnemyWindow = 1.0f; //! 同じ敵からのHP吸収を制限する期間（秒）。
		bool awakeningEnabled = false; //! 武器固有の解放を使用できるか。
		float awakeningOnHit = 0.01f; //! 命中したときの解放ゲージ増加量。
		float awakeningOnKill = 0.10f; //! 撃破したときの解放ゲージ増加量。
		float awakeningOnJustDodge = 0.15f; //! ジャスト回避成功時の解放ゲージ増加量。
		float awakeningDecayRate = 0.05f; //! 行動していないときの1秒あたりのゲージ減衰量。
		float awakeningDecayDelay = 1.0f; //! ゲージを最後に得てから減衰が始まるまでの時間（秒）。
		float awakeningDuration = 8.0f; //! 発動直後の解放時間と、報酬で戻せる残り時間の上限（秒）。
		float awakeningMoveSpeed = 1.4f; //! 解放中の移動速度倍率。
		float awakeningDamageScale = 2.0f; //! 解放中の射撃ダメージ倍率。
		float awakeningFireSpeed = 1.8f; //! 解放中に発射タイマーを進める倍率。
		int awakeningMaxTargets = 4; //! 解放中の1発で命中する敵の最大数。
		float awakeningTimeOnKill = 0.85f; //! 解放中の撃破で残り時間に加算する秒数。
		float awakeningTimeOnJustDodge = 2.0f; //! 解放中のジャスト回避で残り時間に加算する秒数。
		int awakeningAmmoOnKill = 2; //! 解放中の撃破でマガジンに戻す弾数。
		int awakeningAmmoOnJustDodge = 4; //! 解放中のジャスト回避でマガジンに戻す弾数。
		float awakeningAbsorbRate = 0.20f; //! 解放中に実際のダメージから吸収するHPの割合。
		float awakeningFovDegrees = 14.0f; //! 解放の持続中に広げる画角（度）。
	};

	//! 設定ファイルを読み込み、範囲を整えた調整値を返す。
	bool LoadTuning(Tuning& tuning)
	{
		nsApp::nsData::ParameterFile file; // ヴァルプルギス用JSONの読み込み状態。
		if (!file.Load("Assets/data/valpurgis.json"))
			return false;

		Tuning next; // 既定値を出発点に読み込んだ調整値。
		// 設定値を読み、非有限値や範囲外の値を安全な設定へ戻す。
		const auto read = [&file](const char* key, float fallback, float min = 0.0f, float max = 10000.0f) {
			const float value = file.GetFloat(key, fallback); // 数値の有効性と範囲を確認する前の設定値。
			return std::isfinite(value) ? std::clamp(value, min, max) : fallback;
		};
		next.moveSpeedScale = read("moveSpeedScale", next.moveSpeedScale, 0.01f);
		if (file.Enter("slide"))
		{
			next.maxCharges = std::clamp(file.GetInt("maxCharges", next.maxCharges), 1, 99);
			next.slideDuration = read("durationSec", next.slideDuration, 0.01f);
			next.slideDistance = read("distanceCm", next.slideDistance, 0.01f);
			next.rechargeTime = read("rechargeSec", next.rechargeTime, 0.01f);
			next.slideCost = read("hpCostRate", next.slideCost, 0.0f, 1.0f);
			next.exitSpeedKeep = read("exitSpeedKeepRate", next.exitSpeedKeep, 0.0f, 1.0f);
			next.carryTime = read("boostDecaySec", next.carryTime);
			next.slideEndLag = read("endLagSec", next.slideEndLag);
			next.inputBuffer = read("inputBufferSec", next.inputBuffer);
			next.postSlideFocusDuration = read("postSlideFocusDurationSec", next.postSlideFocusDuration);
			next.postSlideFireInterval = read("postSlideFireIntervalSec", next.postSlideFireInterval, 0.01f);
			next.postSlideSpreadScale = read("postSlideSpreadScale", next.postSlideSpreadScale, 0.0f, 1.0f);
			next.postSlideRecoilScale = read("postSlideRecoilScale", next.postSlideRecoilScale, 0.0f, 1.0f);
			file.Leave();
		}
		if (file.Enter("justDodge"))
		{
			next.dodgeTime = read("windowSec", next.dodgeTime, 0.01f);
			next.dodgeDistance = read("distanceCm", next.dodgeDistance);
			next.dodgeHeal = read("healRate", next.dodgeHeal, 0.0f, 1.0f);
			next.dodgeCooldown = read("cooldownSec", next.dodgeCooldown);
			next.miasmaPause = read("miasmaPauseSec", next.miasmaPause);
			file.Leave();
		}
		if (file.Enter("combat"))
		{
			next.commonKillCharges = read("commonKillCharges", next.commonKillCharges, 0.0f, 1.0f);
			next.killRechargeCooldown = read("killRechargeCooldownSec", next.killRechargeCooldown);
			next.killMiasmaPause = read("killMiasmaPauseSec", next.killMiasmaPause);
			next.rearDamageBonus = read("rearDamageBonus", next.rearDamageBonus, 0.0f, 2.0f);
			next.rearDot = read("rearDot", next.rearDot, -1.0f, 0.0f);
			next.hitStop = read("hitStopSec", next.hitStop, 0.0f, 0.2f);
			file.Leave();
		}
		if (file.Enter("effects"))
		{
			next.slideFovDegrees = read("slideFovDegrees", next.slideFovDegrees, 0.0f, 25.0f);
			next.fovBlendRate = read("fovBlendRate", next.fovBlendRate, 0.01f);
			next.killKnockback = read("killKnockbackCm", next.killKnockback, 0.0f, 300.0f);
			next.awakenedKillKnockback = read("awakenedKillKnockbackCm", next.awakenedKillKnockback, 0.0f, 300.0f);
			next.awakenedKillFovDegrees = read("awakenedKillFovDegrees", next.awakenedKillFovDegrees, 0.0f, 5.0f);
			file.Leave();
		}
		if (file.Enter("spawn"))
		{
			next.relicPosition.x = read("x", next.relicPosition.x, -100000.0f, 100000.0f);
			next.relicPosition.y = read("y", next.relicPosition.y, -100000.0f, 100000.0f);
			next.relicPosition.z = read("z", next.relicPosition.z, -100000.0f, 100000.0f);
			next.relicAuraRadius = read("auraRadiusCm", next.relicAuraRadius, 1.0f);
			next.relicPickupRadius = (std::min)(next.relicAuraRadius, read("pickupRadiusCm", next.relicPickupRadius, 1.0f, next.relicAuraRadius));
			next.relicHoldTime = read("holdSec", next.relicHoldTime, 0.01f);
			file.Leave();
		}
		if (file.Enter("miasma"))
		{
			next.baseDrain = read("baseRatePerSec", next.baseDrain, 0.0f, 1.0f);
			next.rampStart = read("rampStartSec", next.rampStart);
			next.rampPerSecond = read("rampPerSec", next.rampPerSecond, 0.0f, 1.0f);
			next.maxDrain = read("maxRatePerSec", next.maxDrain, next.baseDrain, 1.0f);
			next.hpFloor = std::clamp(file.GetInt("hpFloor", next.hpFloor), 1, 10000);
			next.graceTime = read("graceAfterPickupSec", next.graceTime);
			next.miasmaOverlay = read("overlayAlpha", next.miasmaOverlay, 0.0f, 1.0f);
			file.Leave();
		}
		if (file.Enter("lifesteal"))
		{
			next.absorbRate = read("rate", next.absorbRate);
			next.lowHpThreshold = read("lowHpThreshold", next.lowHpThreshold, 0.0f, 1.0f);
			next.lowHpMultiplier = read("lowHpMultiplier", next.lowHpMultiplier);
			next.perHitCap = read("perHitCap", next.perHitCap);
			next.perEnemyCap = read("perEnemyCap", next.perEnemyCap);
			next.perEnemyWindow = read("perEnemyWindowSec", next.perEnemyWindow, 0.01f);
			file.Leave();
		}
		if (file.Enter("awakening"))
		{
			next.awakeningEnabled = file.GetBool("enabled", next.awakeningEnabled);
			next.awakeningOnHit = read("gaugeOnHit", next.awakeningOnHit, 0.0f, 1.0f);
			next.awakeningOnKill = read("gaugeOnKill", next.awakeningOnKill, 0.0f, 1.0f);
			next.awakeningOnJustDodge = read("gaugeOnJustDodge", next.awakeningOnJustDodge, 0.0f, 1.0f);
			next.awakeningDecayRate = read("gaugeDecayPerSec", next.awakeningDecayRate, 0.0f, 1.0f);
			next.awakeningDecayDelay = read("gaugeDecayDelaySec", next.awakeningDecayDelay);
			next.awakeningDuration = read("durationSec", next.awakeningDuration, 0.01f);
			next.awakeningMoveSpeed = read("moveSpeedScale", next.awakeningMoveSpeed, 0.01f);
			next.awakeningDamageScale = read("damageScale", next.awakeningDamageScale, 1.0f, 5.0f);
			next.awakeningFireSpeed = read("fireSpeedScale", next.awakeningFireSpeed, 1.0f, 3.0f);
			next.awakeningMaxTargets = std::clamp(file.GetInt("maxTargetsPerShot", next.awakeningMaxTargets), 1, 8);
			next.awakeningTimeOnKill = read("extraTimeOnKillSec", next.awakeningTimeOnKill, 0.0f, next.awakeningDuration);
			next.awakeningTimeOnJustDodge = read("extraTimeOnJustDodgeSec", next.awakeningTimeOnJustDodge, 0.0f, next.awakeningDuration);
			next.awakeningAmmoOnKill = std::clamp(file.GetInt("ammoOnKill", next.awakeningAmmoOnKill), 0, 40);
			next.awakeningAmmoOnJustDodge = std::clamp(file.GetInt("ammoOnJustDodge", next.awakeningAmmoOnJustDodge), 0, 40);
			next.awakeningAbsorbRate = read("lifestealRate", next.awakeningAbsorbRate, 0.0f, 1.0f);
			next.awakeningFovDegrees = read("fovDegrees", next.awakeningFovDegrees, 0.0f, 25.0f);
			file.Leave();
		}
		tuning = next;
		return true;
	}

	//! 初回参照時に設定を読み込み、保持している調整値を返す。
	Tuning& Settings()
	{
		// 読み込んだ調整値を起動中保持する。
		static Tuning tuning = [] {
			Tuning value; // 初回読み込みに使う調整値。
			LoadTuning(value);
			return value;
		}();
		return tuning;
	}

	//! 時間を進め、誤差程度の残り時間を0に揃える。
	float Remaining(float seconds, float dt)
	{
		const float remaining = seconds - dt; // 経過時間を引いたタイマー値。
		return remaining > TIMER_EPSILON ? remaining : 0.0f;
	}

	//! 指定した経過時間までの瘴気消費量を最大HP比率で計算する。
	double AccumulatedDrain(double seconds, const Tuning& tuning)
	{
		/* 1秒ごとの増加分を積分し、段差をまたいだフレームでも同じ量を引く。*/
		const double ramp = (std::max)(0.0, seconds - tuning.rampStart); // 消費量の増加が始まってからの経過秒数。
		const double limit = tuning.maxDrain - tuning.baseDrain; // 基本消費に上乗せできる割合の上限。
		const double increment = tuning.rampPerSecond; // 1秒進むごとの消費率の増分。
		if (increment == 0.0 || limit <= 0.0)
			return seconds * tuning.baseDrain;

		const double whole = std::floor(ramp); // 段階的な増加が終わった秒数。
		const double rising = (std::min)(whole, std::ceil(limit / increment)); // 消費率が上限に達する前に経過した秒数。
		const double risingDrain = increment * rising * (rising - 1.0) * 0.5; // 上限に達するまでの増加分。
		const double cappedDrain = (whole - rising) * limit; // 上限に達したあとの増加分。
		const double partialDrain = (ramp - whole) * (std::min)(whole * increment, limit); // 1秒未満の端数の増加分。
		const double extra = risingDrain + cappedDrain + partialDrain; // 基本消費に上乗せする合計。
		return seconds * tuning.baseDrain + extra;
	}
}

namespace nsApp::nsActor
{
	bool Valpurgis::Acquire()
	{
		if (acquired_)
			return false;

		acquired_ = true;
		charges_ = Settings().maxCharges;
		graceRemaining_ = Settings().graceTime;
		return true;
	}


	Vector3 Valpurgis::GetRelicPosition() { return Settings().relicPosition; }
	float Valpurgis::GetRelicAuraRadius() { return Settings().relicAuraRadius; }
	float Valpurgis::GetRelicPickupRadius() { return Settings().relicPickupRadius; }
	float Valpurgis::GetRelicHoldDuration() { return Settings().relicHoldTime; }


	void Valpurgis::CancelActions(bool clearAwakeningGauge)
	{
		awakeningRemaining_ = 0.0;
		awakeningActiveThisFrame_ = false;
		if (clearAwakeningGauge)
		{
			awakeningGauge_ = 0.0f;
			awakeningDecayDelay_ = 0.0f;
		}
		slideRemaining_ = 0.0f;
		slideEndLag_ = 0.0f;
		slideBuffer_ = 0.0f;
		carryRemaining_ = 0.0f;
		focusRemaining_ = 0.0f;
		dodgeRemaining_ = 0.0f;
		dodgedThisFrame_ = false;
		dodgeFeedback_ = 0.0f;
		fovOffset_ = 0.0f;
		killFovKickRemaining_ = 0.0f;
		miasmaOverlay_ = 0.0f;
		slidThisFrame_ = false;
	}


	void Valpurgis::Update(Player& player, float dt)
	{
		const bool equipped = player.IsValpurgisEquipped(); // 現在のフレームでヴァルプルギスを構えているか。
		if (equipped)
			Acquire();
		if (!acquired_)
			return;

		const Tuning& tuning = Settings(); // 固有アクションに適用する調整値。
		playTime_ += dt;
		killRechargeCooldown_ = Remaining(killRechargeCooldown_, dt);
		dodgeCooldown_ = Remaining(dodgeCooldown_, dt);
		dodgeFeedback_ = Remaining(dodgeFeedback_, dt);
		killFovKickRemaining_ = Remaining(killFovKickRemaining_, dt);
		const float awakeningTime = UpdateAwakening(player, dt, equipped); // このフレームで解放が有効だった秒数。
		const float fovTarget = IsAwakened() ? tuning.awakeningFovDegrees : (equipped && IsSliding() ? tuning.slideFovDegrees : 0.0f); // 現在の状態で目標とする画角の加算値（度）。
		fovOffset_ += (fovTarget - fovOffset_) * (1.0f - std::exp(-tuning.fovBlendRate * dt));
		const float protectedTime = (std::max)({graceRemaining_, miasmaPause_, awakeningTime}); // 瘴気が止まる条件のうち、最も長く残っている秒数。
		graceRemaining_ = Remaining(graceRemaining_, dt);
		miasmaPause_ = Remaining(miasmaPause_, dt);

		charges_ = (std::min)(charges_, tuning.maxCharges);
		if (charges_ < tuning.maxCharges)
		{
			rechargeElapsed_ += dt;
			while (rechargeElapsed_ + TIMER_EPSILON >= tuning.rechargeTime && charges_ < tuning.maxCharges)
			{
				rechargeElapsed_ = Remaining(rechargeElapsed_, tuning.rechargeTime);
				++charges_;
			}
			if (charges_ == tuning.maxCharges)
				rechargeElapsed_ = 0.0f;
		}

		if (!equipped)
		{
			CancelActions();
			return;
		}

		slidThisFrame_ = false;
		dodgedThisFrame_ = false;
		slideEndLag_ = Remaining(slideEndLag_, dt);
		slideBuffer_ = Remaining(slideBuffer_, dt);
		focusRemaining_ = Remaining(focusRemaining_, dt);
		miasmaOverlay_ = 0.0f;
#ifdef ENABLE_DEBUG_COMMANDS
		if (debugMiasmaDisabled_)
			return;
#endif
		const float drainTime = Remaining(dt, protectedTime); // このフレーム中に瘴気でHPを消費する秒数。
		if (drainTime > 0.0f)
		{
			const double nextTime = timeSinceHit_ + drainTime; // 今回の瘴気消費を含めた累積時間。
			const double drainRate = AccumulatedDrain(nextTime, tuning) - AccumulatedDrain(timeSinceHit_, tuning); // 今回のHP消費量を最大HPに対する割合で取得する。
			timeSinceHit_ = nextTime;
			SpendHP(player, static_cast<float>(drainRate * player.GetMaxHP()), drainFraction_);
			miasmaOverlay_ = tuning.miasmaOverlay;
		}
		else if (graceRemaining_ > 0.0f && !IsMiasmaPaused())
		{
			miasmaOverlay_ = tuning.miasmaOverlay * 0.3f;
		}
	}


	bool Valpurgis::IsAwakeningEnabled() const { return Settings().awakeningEnabled; }


	bool Valpurgis::IsAwakeningReady() const
	{
		return IsAwakeningEnabled() && awakeningGauge_ >= 1.0f && !IsAwakened();
	}


	float Valpurgis::GetAwakeningTimeRatio() const
	{
		return std::clamp(GetAwakeningRemaining() / Settings().awakeningDuration, 0.0f, 1.0f);
	}


	float Valpurgis::UpdateAwakening(Player& player, float dt, bool equipped)
	{
		const Tuning& tuning = Settings(); // 固有アクションに適用する調整値。
		awakeningActiveThisFrame_ = false;
		if (!tuning.awakeningEnabled)
		{
			awakeningRemaining_ = 0.0;
			awakeningGauge_ = 0.0f;
			awakeningDecayDelay_ = 0.0f;
			return 0.0f;
		}

		if (equipped && IsAwakeningReady() && player.GetIntent().bAwakeningTrigger_ && !player.IsHealing())
		{
			awakeningRemaining_ = tuning.awakeningDuration;
			awakeningGauge_ = 0.0f;
			awakeningDecayDelay_ = 0.0f;
			slideEndLag_ = 0.0f;
			exhaustedAtSlideStart_ = false;
			if (auto* weapon = player.GetWeaponInventory().GetCurrentWeapon())
			{
				weapon->CancelReload();
				weapon->AddLoadedAmmo(weapon->GetMaxAmmo());
			}
			player.PublishGameEvent(nsEvent::EnGameEvent::ValpurgisAwakeningStarted, player.GetEyePosition());
		}

		if (awakeningRemaining_ > TIMER_EPSILON && equipped)
		{
			const float activeTime = (std::min)(GetAwakeningRemaining(), dt); // このフレームのうち解放が持続した時間。
			awakeningRemaining_ = (std::max)(0.0, awakeningRemaining_ - dt);
			awakeningActiveThisFrame_ = true;
			return activeTime;
		}
		awakeningRemaining_ = 0.0;

		/* 満タンになったら、発動するタイミングを選べるよう減衰を止める。 */
		if (awakeningGauge_ < 1.0f)
		{
			const float decayTime = Remaining(dt, awakeningDecayDelay_); // 今のフレームで実際にゲージが減衰する時間。
			awakeningDecayDelay_ = Remaining(awakeningDecayDelay_, dt);
			awakeningGauge_ = Remaining(awakeningGauge_, tuning.awakeningDecayRate * decayTime);
		}
		return 0.0f;
	}


	void Valpurgis::AddAwakeningGauge(Player& player, float amount)
	{
		if (!IsAwakeningEnabled() || IsAwakened() || awakeningGauge_ >= 1.0f || amount <= 0.0f)
			return;

		awakeningDecayDelay_ = Settings().awakeningDecayDelay;
		awakeningGauge_ += amount;
		if (awakeningGauge_ >= 1.0f - TIMER_EPSILON)
		{
			awakeningGauge_ = 1.0f;
			player.PublishGameEvent(nsEvent::EnGameEvent::ValpurgisAwakeningReady, player.GetEyePosition());
		}
	}


	Vector3 Valpurgis::Move(Player& player, const Vector3& normalVelocity, const Vector3& forward, bool hasMoveInput, float sprintBonus, float dt)
	{
		const Tuning& tuning = Settings(); // 固有アクションに適用する調整値。
		if (hasMoveInput)
			focusRemaining_ = 0.0f;

		const bool pressed = player.GetIntent().bSlideTrigger_; // このフレームにスライドが入力されたか。
		if (pressed)
			slideBuffer_ = tuning.inputBuffer;

		if (dt <= 0.0f)
			return normalVelocity;

		const bool hasDirection = normalVelocity.Dot(normalVelocity) > 0.0f; // 通常移動から進行方向を取得できるか。
		const Vector3& direction = hasDirection ? normalVelocity : forward; // 移動系アクションの方向に使う入力速度または前方。
		const bool canDodge = !IsSliding() && !IsDodging() && dodgeCooldown_ <= 0.0f && !player.IsHealing(); // 新しい回避を開始できるか。
		if (player.GetIntent().bJustDodgeTrigger_ && canDodge)
		{
			dodgeDirection_ = hasDirection ? direction : Vector3(forward.z, 0.0f, -forward.x);
			dodgeDirection_.Normalize();
			dodgeOrigin_ = player.GetPosition();
			dodgeRemaining_ = tuning.dodgeTime;
			dodgeCooldown_ = tuning.dodgeTime + tuning.dodgeCooldown;
			dodgeRewarded_ = false;
			carryRemaining_ = 0.0f;
			focusRemaining_ = 0.0f;
			player.GetWeaponInventory().CancelReload();
		}

		float moveTime = dt; // このフレームでまだ移動に使っていない時間。
		Vector3 displacement = Vector3::Zero; // 回避、スライド、通常移動を合計した変位。
		if (IsDodging() && !(dodgeRewarded_ && (pressed || slideBuffer_ > 0.0f) && (IsAwakened() || charges_ > 0)))
		{
			const float dodgeTime = (std::min)(dodgeRemaining_, moveTime); // このフレームで回避移動に使う時間。
			displacement += dodgeDirection_ * (tuning.dodgeDistance / tuning.dodgeTime * dodgeTime);
			dodgeRemaining_ = Remaining(dodgeRemaining_, dodgeTime);
			moveTime -= dodgeTime;
			dodgedThisFrame_ = true;
		}

		const bool canStartSlide = !IsSliding() && (!IsDodging() || dodgeRewarded_); // 現在のアクションからスライドへ移れるか。
		const bool hasSlideCharge = IsAwakened() || (charges_ > 0 && slideEndLag_ <= 0.0f); // スライドを消費できるか。
		if (moveTime > 0.0f && (pressed || slideBuffer_ > 0.0f) && canStartSlide && hasSlideCharge)
		{
			dodgeRemaining_ = 0.0f;
			StartSlide(player, direction, sprintBonus);
		}

		while (IsSliding() && moveTime > 0.0f)
		{
			const float slideTime = (std::min)(slideRemaining_, moveTime); // このフレームでスライド移動に使う時間。
			displacement += slideDirection_ * (slideSpeed_ * slideTime);
			moveTime -= slideTime;
			slideRemaining_ = Remaining(slideRemaining_, slideTime);
			slidThisFrame_ = true;
			if (IsSliding())
				break;

			/* 先行入力があれば、集中せず次のスライドへ進む。 */
			if (slideBuffer_ > 0.0f && (IsAwakened() || (!exhaustedAtSlideStart_ && charges_ > 0)))
			{
				StartSlide(player, direction, sprintBonus);
				continue;
			}
			/* 移動入力がなければ慣性を止め、スライドが終わった時点から集中射撃を始める。 */
			focusRemaining_ = hasMoveInput ? 0.0f : Remaining(tuning.postSlideFocusDuration, moveTime);
			carryRemaining_ = hasMoveInput ? tuning.carryTime : 0.0f;
			if (exhaustedAtSlideStart_)
				slideEndLag_ = Remaining(tuning.slideEndLag, moveTime);
		}

		/* 残り時間は、スライド終了時の速度から通常の入力速度へ戻す。*/
		displacement += normalVelocity * moveTime;
		if (carryRemaining_ > 0.0f && tuning.carryTime > 0.0f)
		{
			const float carryStep = (std::min)(moveTime, carryRemaining_); // このフレームでスライド慣性が残る時間。
			const float carryWeight = std::clamp((carryRemaining_ - carryStep * 0.5f) / tuning.carryTime, 0.0f, 1.0f); // 経過時間に応じた慣性移動の平均割合。
			const Vector3 carriedVelocity = slideDirection_ * (slideSpeed_ * tuning.exitSpeedKeep); // スライドを終えたときに引き継ぐ速度。
			displacement += (carriedVelocity - normalVelocity) * (carryWeight * carryStep);
			carryRemaining_ -= carryStep;
		}
		return displacement * (1.0f / dt);
	}


	void Valpurgis::StartSlide(Player& player, const Vector3& direction, float sprintBonus)
	{
		const Tuning& tuning = Settings(); // 固有アクションに適用する調整値。
		if (!IsAwakened())
			--charges_;
		exhaustedAtSlideStart_ = !IsAwakened() && charges_ == 0;
		slideBuffer_ = 0.0f;
		slideRemaining_ = tuning.slideDuration;
		slideDirection_ = direction;
		slideDirection_.Normalize();
		slideSpeed_ = tuning.slideDistance / tuning.slideDuration + sprintBonus;
		carryRemaining_ = 0.0f;
		focusRemaining_ = 0.0f;
		player.GetWeaponInventory().CancelReload();
		player.SetHealing(false);
		player.SetMedkitProgress(0.0f);
		SpendHP(player, player.GetMaxHP() * tuning.slideCost, costFraction_);
		player.PublishGameEvent(nsEvent::EnGameEvent::ValpurgisSlideStarted, player.GetPosition(), slideDirection_);
	}


	bool Valpurgis::WasInDodgeRange(const Vector3& origin, float radius) const
	{
		if (!IsDodging())
			return false;

		Vector3 offset = dodgeOrigin_ - origin; // 攻撃の中心から回避開始地点までの差。
		offset.y = 0.0f;
		return offset.Dot(offset) <= radius * radius;
	}


	void Valpurgis::RewardAwakenedAction(Player& player, float seconds, int rounds)
	{
		/* 倒し続ける・避け続ける間は維持できる。残り時間の上限は発動直後と同じ。 */
		const double duration = Settings().awakeningDuration; // 解放の残り時間を補充できる上限。
		awakeningRemaining_ = (std::min)(duration, awakeningRemaining_ + seconds);
		if (auto* weapon = player.GetWeaponInventory().GetCurrentWeapon())
			weapon->AddLoadedAmmo(rounds);
	}


	bool Valpurgis::TryDodge(Player& player)
	{
		if (!IsDodging() || !player.IsValpurgisEquipped())
			return false;

		/* 同じステップ中に複数の攻撃を避けても、報酬は一度だけ。 */
		if (dodgeRewarded_)
			return true;

		const Tuning& tuning = Settings(); // 固有アクションに適用する調整値。
		dodgeRewarded_ = true;
		dodgeFeedback_ = tuning.dodgeCooldown;
		slideEndLag_ = 0.0f;
		charges_ = (std::min)(charges_ + 1, tuning.maxCharges);
		if (charges_ == tuning.maxCharges)
			rechargeElapsed_ = 0.0f;
		miasmaPause_ = (std::max)(miasmaPause_, tuning.miasmaPause);
		timeSinceHit_ = 0.0;
		drainFraction_ = 0.0f;
		miasmaOverlay_ = 0.0f;
		HealHP(player, player.GetMaxHP() * tuning.dodgeHeal);
		if (IsAwakened())
			RewardAwakenedAction(player, tuning.awakeningTimeOnJustDodge, tuning.awakeningAmmoOnJustDodge);
		AddAwakeningGauge(player, tuning.awakeningOnJustDodge);
		player.PublishGameEvent(nsEvent::EnGameEvent::PlayerJustDodged, player.GetEyePosition());
#ifdef ENABLE_DEBUG_COMMANDS
		DebugPrintW(L"[Valpurgis] Just dodge: success\n");
#endif
		return true;
	}


	void Valpurgis::OnKill(Player& player, IEnemy& enemy, const Vector3& hitPoint, const Vector3& shotDirection)
	{
		const Tuning& tuning = Settings(); // 固有アクションに適用する調整値。
		const bool awakened = IsAwakened(); // 解放中の撃破報酬と演出を使うか。
		enemy.StartDeathKnockback(shotDirection, awakened ? tuning.awakenedKillKnockback : tuning.killKnockback);
		if (awakened)
		{
			killFovKickRemaining_ = KILL_FOV_KICK_DURATION;
			RewardAwakenedAction(player, tuning.awakeningTimeOnKill, tuning.awakeningAmmoOnKill);
		}

		AddAwakeningGauge(player, tuning.awakeningOnKill);
		const auto killEvent = awakened ? nsEvent::EnGameEvent::ValpurgisAwakenedKill : nsEvent::EnGameEvent::ValpurgisKilled; // 威力に応じた撃破演出の通知。
		player.PublishGameEvent(killEvent, hitPoint, shotDirection);
		miasmaPause_ = (std::max)(miasmaPause_, tuning.killMiasmaPause);
		if (miasmaPause_ > 0.0f)
			miasmaOverlay_ = 0.0f;
		if (killRechargeCooldown_ > 0.0f || charges_ >= tuning.maxCharges)
			return;

		killRechargeCooldown_ = tuning.killRechargeCooldown;
		if (enemy.IsSpecialEnemy())
		{
			charges_ = tuning.maxCharges;
			rechargeElapsed_ = 0.0f;
			slideEndLag_ = 0.0f;
			return;
		}
		rechargeElapsed_ += tuning.commonKillCharges * tuning.rechargeTime;
		if (rechargeElapsed_ + TIMER_EPSILON >= tuning.rechargeTime)
		{
			rechargeElapsed_ = Remaining(rechargeElapsed_, tuning.rechargeTime);
			++charges_;
			if (charges_ == tuning.maxCharges)
				rechargeElapsed_ = 0.0f;
		}
	}


	int Valpurgis::ApplyDamageBonus(IEnemy& enemy, const Vector3& from, int damage) const
	{
		const Tuning& tuning = Settings(); // 固有アクションに適用する調整値。
		float scale = IsAwakened() ? tuning.awakeningDamageScale : 1.0f; // 解放と背面命中を反映するダメージ倍率。
		Vector3 toShooter = from - enemy.GetPosition(); // 敵から発射位置への方向を求めるための位置差。
		toShooter.y = 0.0f;
		if (toShooter.Dot(toShooter) > TIMER_EPSILON)
		{
			toShooter.Normalize();
			if (enemy.GetFacingDirection().Dot(toShooter) <= tuning.rearDot)
				scale *= 1.0f + tuning.rearDamageBonus;
		}
		return static_cast<int>(std::lround(damage * scale));
	}


	float Valpurgis::GetChargeFraction() const { return rechargeElapsed_ / Settings().rechargeTime; }
	float Valpurgis::GetHitStopDuration() const { return Settings().hitStop; }
	float Valpurgis::GetFovOffset() const
	{
		const float kick = killFovKickRemaining_ / KILL_FOV_KICK_DURATION; // 撃破時に広げる画角の残り割合。
		return DirectX::XMConvertToRadians(fovOffset_ + Settings().awakenedKillFovDegrees * kick * kick);
	}


	void Valpurgis::OnHit(Player& player, IEnemy& enemy, int damageDealt)
	{
		if (damageDealt <= 0)
			return;

		timeSinceHit_ = 0.0;
		const Tuning& tuning = Settings(); // 固有アクションに適用する調整値。
		const float hpRate = static_cast<float>(player.GetTotalHP()) / player.GetMaxHP(); // 一時HPを含む現在の体力の割合。
		AddAwakeningGauge(player, tuning.awakeningOnHit);
		const float absorbRate = IsAwakened() ? tuning.awakeningAbsorbRate : tuning.absorbRate; // 解放の有無に応じたHP吸収の基本割合。
		const float rate = hpRate <= tuning.lowHpThreshold ? absorbRate * tuning.lowHpMultiplier : absorbRate; // 低体力時の増加を含むHP吸収割合。
		const float missingHP = (std::max)(0.0f, player.GetMaxHP() - player.GetCurrentHP() - healFraction_); // 既に繰り越した回復端数を除いて回復できる体力。
		const float amount = (std::min)({damageDealt * rate, tuning.perHitCap, missingHP}); // 命中1回の上限と最大HPで制限した吸収量。
		const float absorb = amount > 0.0f ? enemy.LimitLifeSteal(amount, tuning.perEnemyCap, playTime_, tuning.perEnemyWindow) : 0.0f; // 敵ごとの上限を適用した実際の回復量。
		HealHP(player, absorb);
#ifdef ENABLE_DEBUG_COMMANDS
		DebugPrintW(L"[Valpurgis] Damage %d, lifesteal %.2f\n", damageDealt, absorb);
#endif
	}


	void Valpurgis::SpendHP(Player& player, float amount, float& fraction)
	{
		const int available = (std::max)(0, player.GetCurrentHP() - Settings().hpFloor); // HP下限を超えずに消費できる体力。
		fraction = (std::min)(amount + fraction, static_cast<float>(available));
		const int spent = static_cast<int>(fraction); // このフレームで実際に引く整数HP。
		fraction -= spent;
		player.AddCurrentHP(-spent);
#ifdef ENABLE_DEBUG_COMMANDS
		if (spent > 0)
			DebugPrintW(L"[Valpurgis] HP -%d => %d\n", spent, player.GetCurrentHP());
#endif
	}


	void Valpurgis::HealHP(Player& player, float amount)
	{
		healFraction_ = (std::min)(healFraction_ + amount, static_cast<float>(player.GetMaxHP() - player.GetCurrentHP()));
		const int healed = static_cast<int>(healFraction_); // このフレームで実際に回復する整数HP。
		healFraction_ -= healed;
		if (healed > 0)
		{
			player.AddCurrentHP(healed);
			player.AddTempHP(0);
#ifdef ENABLE_DEBUG_COMMANDS
			DebugPrintW(L"[Valpurgis] HP +%d => %d\n", healed, player.GetCurrentHP());
#endif
		}
	}


	float Valpurgis::GetMoveSpeedScale() const
	{
		return IsAwakened() ? Settings().awakeningMoveSpeed : Settings().moveSpeedScale;
	}


	float Valpurgis::GetFocusedFireInterval() const
	{
		return IsFireFocused() ? Settings().postSlideFireInterval : 0.0f;
	}

	float Valpurgis::GetFireSpeedScale() const { return IsAwakened() ? Settings().awakeningFireSpeed : 1.0f; }
	int Valpurgis::GetAwakenedMaxTargets() const { return Settings().awakeningMaxTargets; }


	float Valpurgis::GetFireSpreadScale() const
	{
		return IsFireFocused() ? Settings().postSlideSpreadScale : 1.0f;
	}


	float Valpurgis::GetFireRecoilScale() const
	{
		return IsFireFocused() ? Settings().postSlideRecoilScale : 1.0f;
	}


	int Valpurgis::GetMaxCharges() const
	{
		return Settings().maxCharges;
	}


#ifdef ENABLE_DEBUG_COMMANDS
	bool Valpurgis::ReloadSettings()
	{
		return LoadTuning(Settings());
	}


	void Valpurgis::ToggleMiasma()
	{
		debugMiasmaDisabled_ = !debugMiasmaDisabled_;
		DebugPrintW(L"[Valpurgis] Miasma %ls\n", debugMiasmaDisabled_ ? L"off" : L"on");
	}
#endif
}
