#include "stdafx.h"
#include "Valpurgis.h"
#include "Player.h"
#include "Src/Actor/Character/Enemy/IEnemy.h"
#include "Src/Data/ParameterFile.h"
#include <algorithm>
#include <cmath>

namespace
{
	constexpr float TIMER_EPSILON = 0.000001f;
	constexpr float KILL_FOV_KICK_DURATION = 0.13f;

	struct Tuning
	{
		float moveSpeedScale = 1.2f;
		int maxCharges = 4;
		float slideDuration = 0.25f;
		float slideDistance = 400.0f;
		float rechargeTime = 1.5f;
		float slideCost = 0.04f;
		float exitSpeedKeep = 0.6f;
		float carryTime = 0.4f;
		float slideEndLag = 0.3f;
		float inputBuffer = 0.08f;
		float postSlideFocusDuration = 1.2f;
		float postSlideFireInterval = 0.08f;
		float postSlideSpreadScale = 0.28f;
		float postSlideRecoilScale = 0.30f;
		float dodgeTime = 0.2f;
		float dodgeDistance = 180.0f;
		float dodgeHeal = 0.05f;
		float dodgeCooldown = 0.5f;
		float miasmaPause = 2.0f;
		float commonKillCharges = 0.5f;
		float killRechargeCooldown = 1.0f;
		float killMiasmaPause = 1.0f;
		float rearDamageBonus = 0.2f;
		float rearDot = -0.5f;
		float hitStop = 0.04f;
		float slideFovDegrees = 10.0f;
		float fovBlendRate = 16.0f;
		float killKnockback = 60.0f;
		float awakenedKillKnockback = 145.0f;
		float awakenedKillFovDegrees = 2.2f;
		Vector3 relicPosition = { -2400.0f, -120.0f, -13200.0f };
		float relicAuraRadius = 1200.0f;
		float relicPickupRadius = 200.0f;
		float relicHoldTime = 1.5f;
		float baseDrain = 0.02f;
		float rampStart = 5.0f;
		float rampPerSecond = 0.01f;
		float maxDrain = 0.08f;
		int hpFloor = 1;
		float graceTime = 30.0f;
		float miasmaOverlay = 0.14f;
		float absorbRate = 0.1f;
		float lowHpThreshold = 0.2f;
		float lowHpMultiplier = 1.5f;
		float perHitCap = 10.0f;
		float perEnemyCap = 15.0f;
		float perEnemyWindow = 1.0f;
		bool awakeningEnabled = false;
		float awakeningOnHit = 0.01f;
		float awakeningOnKill = 0.10f;
		float awakeningOnJustDodge = 0.15f;
		float awakeningDecayRate = 0.05f;
		float awakeningDecayDelay = 1.0f;
		float awakeningDuration = 8.0f;
		float awakeningMoveSpeed = 1.4f;
		float awakeningDamageScale = 2.0f;
		float awakeningFireSpeed = 1.8f;
		int awakeningMaxTargets = 4;
		float awakeningTimeOnKill = 0.85f;
		float awakeningTimeOnJustDodge = 2.0f;
		int awakeningAmmoOnKill = 2;
		int awakeningAmmoOnJustDodge = 4;
		float awakeningAbsorbRate = 0.20f;
		float awakeningFovDegrees = 14.0f;
	};

	bool LoadTuning(Tuning& tuning)
	{
		nsApp::nsData::ParameterFile file;
		if (!file.Load("Assets/data/valpurgis.json"))
			return false;

		Tuning next;
		const auto read = [&file](const char* key, float fallback, float min = 0.0f, float max = 10000.0f) {
			const float value = file.GetFloat(key, fallback);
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

	Tuning& Settings()
	{
		static Tuning tuning = [] {
			Tuning value;
			LoadTuning(value);
			return value;
		}();
		return tuning;
	}

	float Remaining(float seconds, float dt)
	{
		const float remaining = seconds - dt;
		return remaining > TIMER_EPSILON ? remaining : 0.0f;
	}

	double AccumulatedDrain(double seconds, const Tuning& tuning)
	{
		/* 1秒ごとの増加分を積分し、段差をまたいだフレームでも同じ量を引く。*/
		const double ramp = (std::max)(0.0, seconds - tuning.rampStart);
		const double limit = tuning.maxDrain - tuning.baseDrain;
		const double increment = tuning.rampPerSecond;
		if (increment == 0.0 || limit <= 0.0)
			return seconds * tuning.baseDrain;

		const double whole = std::floor(ramp);
		const double rising = (std::min)(whole, std::ceil(limit / increment));
		const double extra = increment * rising * (rising - 1.0) * 0.5
			+ (whole - rising) * limit + (ramp - whole) * (std::min)(whole * increment, limit);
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
		const bool equipped = player.IsValpurgisEquipped();
		if (equipped)
			Acquire();
		if (!acquired_)
			return;

		const Tuning& tuning = Settings();
		playTime_ += dt;
		killRechargeCooldown_ = Remaining(killRechargeCooldown_, dt);
		dodgeCooldown_ = Remaining(dodgeCooldown_, dt);
		dodgeFeedback_ = Remaining(dodgeFeedback_, dt);
		killFovKickRemaining_ = Remaining(killFovKickRemaining_, dt);
		const float awakeningTime = UpdateAwakening(player, dt, equipped);
		const float fovTarget = IsAwakened() ? tuning.awakeningFovDegrees : (equipped && IsSliding() ? tuning.slideFovDegrees : 0.0f);
		fovOffset_ += (fovTarget - fovOffset_) * (1.0f - std::exp(-tuning.fovBlendRate * dt));
		const float protectedTime = (std::max)({graceRemaining_, miasmaPause_, awakeningTime});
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
		const float drainTime = Remaining(dt, protectedTime);
		if (drainTime > 0.0f)
		{
			const double nextTime = timeSinceHit_ + drainTime;
			const double drainRate = AccumulatedDrain(nextTime, tuning) - AccumulatedDrain(timeSinceHit_, tuning);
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
		const Tuning& tuning = Settings();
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
			const float activeTime = (std::min)(GetAwakeningRemaining(), dt);
			awakeningRemaining_ = (std::max)(0.0, awakeningRemaining_ - dt);
			awakeningActiveThisFrame_ = true;
			return activeTime;
		}
		awakeningRemaining_ = 0.0;

		/* 満タンになったら、発動するタイミングを選べるよう減衰を止める。 */
		if (awakeningGauge_ < 1.0f)
		{
			const float decayTime = Remaining(dt, awakeningDecayDelay_);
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
		const Tuning& tuning = Settings();
		if (hasMoveInput)
			focusRemaining_ = 0.0f;

		const bool pressed = player.GetIntent().bSlideTrigger_;
		if (pressed)
			slideBuffer_ = tuning.inputBuffer;

		if (dt <= 0.0f)
			return normalVelocity;

		const bool hasDirection = normalVelocity.Dot(normalVelocity) > 0.0f;
		const Vector3& direction = hasDirection ? normalVelocity : forward;
		if (player.GetIntent().bJustDodgeTrigger_ && !IsSliding() && !IsDodging() &&
			dodgeCooldown_ <= 0.0f && !player.IsHealing())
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

		float moveTime = dt;
		Vector3 displacement = Vector3::Zero;
		if (IsDodging() && !(dodgeRewarded_ && (pressed || slideBuffer_ > 0.0f) && (IsAwakened() || charges_ > 0)))
		{
			const float dodgeTime = (std::min)(dodgeRemaining_, moveTime);
			displacement += dodgeDirection_ * (tuning.dodgeDistance / tuning.dodgeTime * dodgeTime);
			dodgeRemaining_ = Remaining(dodgeRemaining_, dodgeTime);
			moveTime -= dodgeTime;
			dodgedThisFrame_ = true;
		}

		if (moveTime > 0.0f && (pressed || slideBuffer_ > 0.0f) && !IsSliding() &&
			(!IsDodging() || dodgeRewarded_) && (IsAwakened() || (charges_ > 0 && slideEndLag_ <= 0.0f)))
		{
			dodgeRemaining_ = 0.0f;
			StartSlide(player, direction, sprintBonus);
		}

		while (IsSliding() && moveTime > 0.0f)
		{
			const float slideTime = (std::min)(slideRemaining_, moveTime);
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
			const float carryStep = (std::min)(moveTime, carryRemaining_);
			const float carryWeight = std::clamp((carryRemaining_ - carryStep * 0.5f) / tuning.carryTime, 0.0f, 1.0f);
			const Vector3 carriedVelocity = slideDirection_ * (slideSpeed_ * tuning.exitSpeedKeep);
			displacement += (carriedVelocity - normalVelocity) * (carryWeight * carryStep);
			carryRemaining_ -= carryStep;
		}
		return displacement * (1.0f / dt);
	}


	void Valpurgis::StartSlide(Player& player, const Vector3& direction, float sprintBonus)
	{
		const Tuning& tuning = Settings();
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

		Vector3 offset = dodgeOrigin_ - origin;
		offset.y = 0.0f;
		return offset.Dot(offset) <= radius * radius;
	}


	void Valpurgis::RewardAwakenedAction(Player& player, float seconds, int rounds)
	{
		/* 倒し続ける・避け続ける間は維持できる。残り時間の上限は発動直後と同じ。 */
		const double duration = Settings().awakeningDuration;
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

		const Tuning& tuning = Settings();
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
		const Tuning& tuning = Settings();
		const bool awakened = IsAwakened();
		enemy.StartDeathKnockback(shotDirection, awakened ? tuning.awakenedKillKnockback : tuning.killKnockback);
		if (awakened)
		{
			killFovKickRemaining_ = KILL_FOV_KICK_DURATION;
			RewardAwakenedAction(player, tuning.awakeningTimeOnKill, tuning.awakeningAmmoOnKill);
		}

		AddAwakeningGauge(player, tuning.awakeningOnKill);
		player.PublishGameEvent(awakened ? nsEvent::EnGameEvent::ValpurgisAwakenedKill : nsEvent::EnGameEvent::ValpurgisKilled,
			hitPoint, shotDirection);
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
		const Tuning& tuning = Settings();
		float scale = IsAwakened() ? tuning.awakeningDamageScale : 1.0f;
		Vector3 toShooter = from - enemy.GetPosition();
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
		const float kick = killFovKickRemaining_ / KILL_FOV_KICK_DURATION;
		return DirectX::XMConvertToRadians(fovOffset_ + Settings().awakenedKillFovDegrees * kick * kick);
	}


	void Valpurgis::OnHit(Player& player, IEnemy& enemy, int damageDealt)
	{
		if (damageDealt <= 0)
			return;

		timeSinceHit_ = 0.0;
		const Tuning& tuning = Settings();
		const float hpRate = static_cast<float>(player.GetTotalHP()) / player.GetMaxHP();
		AddAwakeningGauge(player, tuning.awakeningOnHit);
		const float absorbRate = IsAwakened() ? tuning.awakeningAbsorbRate : tuning.absorbRate;
		const float rate = hpRate <= tuning.lowHpThreshold ? absorbRate * tuning.lowHpMultiplier : absorbRate;
		const float missingHP = (std::max)(0.0f, player.GetMaxHP() - player.GetCurrentHP() - healFraction_);
		const float amount = (std::min)({damageDealt * rate, tuning.perHitCap, missingHP});
		const float absorb = amount > 0.0f ? enemy.LimitLifeSteal(amount, tuning.perEnemyCap, playTime_, tuning.perEnemyWindow) : 0.0f;
		HealHP(player, absorb);
#ifdef ENABLE_DEBUG_COMMANDS
		DebugPrintW(L"[Valpurgis] Damage %d, lifesteal %.2f\n", damageDealt, absorb);
#endif
	}


	void Valpurgis::SpendHP(Player& player, float amount, float& fraction)
	{
		const int available = (std::max)(0, player.GetCurrentHP() - Settings().hpFloor);
		fraction = (std::min)(amount + fraction, static_cast<float>(available));
		const int spent = static_cast<int>(fraction);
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
		const int healed = static_cast<int>(healFraction_);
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
