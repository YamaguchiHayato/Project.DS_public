#pragma once

namespace nsApp::nsActor
{
	class IEnemy;
	class Player;

	class Valpurgis
	{
	public:
		bool Acquire();
		static Vector3 GetRelicPosition();
		static float GetRelicAuraRadius();
		static float GetRelicPickupRadius();
		static float GetRelicHoldDuration();
		void CancelActions(bool clearAwakeningGauge = false);
		void Update(Player& player, float dt);
		Vector3 Move(Player& player, const Vector3& normalVelocity, const Vector3& forward, bool hasMoveInput, float sprintBonus, float dt);
		bool TryDodge(Player& player);
		bool WasInDodgeRange(const Vector3& origin, float radius) const;
		void OnKill(Player& player, IEnemy& enemy, const Vector3& hitPoint, const Vector3& shotDirection);
		int ApplyDamageBonus(IEnemy& enemy, const Vector3& from, int damage) const;
		float GetHitStopDuration() const;
		float GetFovOffset() const;
		void OnHit(Player& player, IEnemy& enemy, int damageDealt);

		float GetMoveSpeedScale() const;
		float GetFocusedFireInterval() const;
		float GetFireSpeedScale() const;
		int GetAwakenedMaxTargets() const;
		float GetFireSpreadScale() const;
		float GetFireRecoilScale() const;
		float GetMiasmaOverlay() const { return miasmaOverlay_; }
		int GetCharges() const { return charges_; }
		int GetMaxCharges() const;
		bool IsSliding() const { return slideRemaining_ > 0.0f; }
		bool SlidThisFrame() const { return slidThisFrame_; }
		bool IsDodging() const { return dodgeRemaining_ > 0.0f || dodgedThisFrame_; }
		bool IsDodgeConfirmed() const { return dodgeFeedback_ > 0.0f; }
		float GetChargeFraction() const;
		bool IsFireFocused() const { return focusRemaining_ > 0.0f; }
		bool IsMiasmaPaused() const { return IsAwakened() || miasmaPause_ > 0.0f; }
		bool IsAwakeningEnabled() const;
		bool IsAwakeningReady() const;
		bool IsAwakened() const { return awakeningActiveThisFrame_; }
		float GetAwakeningGauge() const { return awakeningGauge_; }
		float GetAwakeningRemaining() const { return static_cast<float>(awakeningRemaining_); }
		float GetAwakeningTimeRatio() const;
		float GetGraceRemaining() const { return graceRemaining_; }

#ifdef ENABLE_DEBUG_COMMANDS
		static bool ReloadSettings();
		void ToggleMiasma();
#endif

	private:
		void StartSlide(Player& player, const Vector3& direction, float sprintBonus);
		float UpdateAwakening(Player& player, float dt, bool equipped);
		void AddAwakeningGauge(Player& player, float amount);
		void RewardAwakenedAction(Player& player, float seconds, int rounds);
		void SpendHP(Player& player, float amount, float& fraction);
		void HealHP(Player& player, float amount);

		bool acquired_ = false;
		bool slidThisFrame_ = false;
		bool exhaustedAtSlideStart_ = false;
		int charges_ = 0;
		float rechargeElapsed_ = 0.0f;
		Vector3 slideDirection_ = Vector3::Zero;
		float slideSpeed_ = 0.0f;
		float slideRemaining_ = 0.0f;
		float slideEndLag_ = 0.0f;
		float slideBuffer_ = 0.0f;
		float carryRemaining_ = 0.0f;
		float focusRemaining_ = 0.0f;
		float dodgeRemaining_ = 0.0f;
		float dodgeCooldown_ = 0.0f;
		float dodgeFeedback_ = 0.0f;
		bool dodgeRewarded_ = false;
		bool dodgedThisFrame_ = false;
		Vector3 dodgeOrigin_ = Vector3::Zero;
		Vector3 dodgeDirection_ = Vector3::Zero;
		float killRechargeCooldown_ = 0.0f;
		float fovOffset_ = 0.0f;
		float killFovKickRemaining_ = 0.0f;
		float awakeningGauge_ = 0.0f;
		float awakeningDecayDelay_ = 0.0f;
		double awakeningRemaining_ = 0.0;
		bool awakeningActiveThisFrame_ = false;
		float miasmaPause_ = 0.0f;
		float graceRemaining_ = 0.0f;
		float miasmaOverlay_ = 0.0f;
		double timeSinceHit_ = 0.0;
		double playTime_ = 0.0;
		float costFraction_ = 0.0f;
		float drainFraction_ = 0.0f;
		float healFraction_ = 0.0f;
#ifdef ENABLE_DEBUG_COMMANDS
		bool debugMiasmaDisabled_ = false;
#endif
	};
}
