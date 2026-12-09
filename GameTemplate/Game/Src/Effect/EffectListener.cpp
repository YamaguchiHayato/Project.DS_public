#include "stdafx.h"
#include "EffectListener.h"
#include "GraphicsSetting.h"

namespace
{
	/*
	 * 通知の種別ごとの再生設定表。
	 * エフェクトが増えても、この表に1行足すだけで対応できる。
	 * 表示倍率は、素材の大きさをこのゲームの縮尺(プレイヤー身長≒175)へ合わせるための値。
	 */
	const std::unordered_map<uint8_t, nsApp::nsEffect::EffectPlaySetting> EFFECT_SETTING_TABLE =
	{
		/* 発射: 銃口に閃光を出し、射線の方向へ向ける。*/
		{ static_cast<uint8_t>(nsApp::nsEvent::EnGameEvent::WeaponFired),
			{ nsApp::nsEffect::EnEffectID::MuzzleFlash, 8.0f, 0.2f, true } },

		/* 命中: 当たった位置に、飛んできた方向へ向けて出す。*/
		{ static_cast<uint8_t>(nsApp::nsEvent::EnGameEvent::BulletHit),
			{ nsApp::nsEffect::EnEffectID::Hit, 10.0f, 0.5f, true } },

		/* ヴァルプルギスのとどめは、着弾点で短く火花を散らす。*/
		{ static_cast<uint8_t>(nsApp::nsEvent::EnGameEvent::ValpurgisKilled),
			{ nsApp::nsEffect::EnEffectID::Explosion, 6.0f, 0.20f, false } },
		{ static_cast<uint8_t>(nsApp::nsEvent::EnGameEvent::ValpurgisAwakenedKill),
			{ nsApp::nsEffect::EnEffectID::Explosion, 10.0f, 0.25f, false } },

		/* 爆発: 爆心地に出す。*/
		{ static_cast<uint8_t>(nsApp::nsEvent::EnGameEvent::BombExploded),
			{ nsApp::nsEffect::EnEffectID::Explosion, 25.0f, 2.0f, false } },

		/* 回復: プレイヤーの位置に出す。*/
		{ static_cast<uint8_t>(nsApp::nsEvent::EnGameEvent::PlayerHealed),
			{ nsApp::nsEffect::EnEffectID::Heal, 15.0f, 1.5f, false } },
	};

	/*
	 * 弱点(頭)に当てたときの命中エフェクト。
	 * 数値を出さない方針なので、血しぶきを大きく・長く出して手応えを伝える。
	 */
	const nsApp::nsEffect::EffectPlaySetting CRITICAL_HIT_SETTING =
		{ nsApp::nsEffect::EnEffectID::Hit, 22.0f, 0.9f, true };

	/*
	 * エフェクト素材の基準軸を、進む向きへ倒すための角度。
	 * 素材は上(Y軸)へ伸びる作りになっているため、そのままだと縦向きに出てしまう。
	 * 90度倒して、射線の方向へ伸びるようにしている。向きが逆なら符号を反転する。
	 */
	constexpr float EFFECT_AXIS_FIX = -1.5708f;			//! 素材の上軸を射線方向へ倒す角度(ラジアン)。
	constexpr float MUZZLE_FLASH_MIN_INTERVAL = 0.08f;	//! 乱射時の銃口閃光を間引く最小間隔(秒)。

	/**
	 * @brief 方向ベクトルから、その向きを向く回転を作る。
	 * @param vDirection 向ける方向(ゼロベクトルなら回転なし)。
	 * @return 生成した回転。
	 */
	Quaternion MakeRotationFromDirection(const Vector3& vDirection)
	{
		/* 方向が指定されていなければ回転させない。*/
		if (vDirection.Length() <= 0.0001f)
			return Quaternion::Identity;

		/* 長さを揃えて方向だけを取り出す。*/
		Vector3 vDir = vDirection;
		vDir.Normalize();

		/* 水平のヨーを求める。*/
		Quaternion qRotation;
		qRotation.SetRotationY(atan2f(vDir.x, vDir.z));

		/* 逆三角関数が扱える範囲へ収める。*/
		float fSin = vDir.y;
		if (fSin > 1.0f)
			fSin = 1.0f;
		else if (fSin < -1.0f)
			fSin = -1.0f;

		/* 上下のピッチをローカル軸で後乗せする。*/
		qRotation.AddRotationX(-asinf(fSin));

		/* 素材の基準軸(上)を、進む向きへ倒す。*/
		qRotation.AddRotationX(EFFECT_AXIS_FIX);

		return qRotation;
	}
}

namespace nsApp
{
	namespace nsEffect
	{
		void EffectListener::OnGameEvent(const nsEvent::GameEvent& stEvent)
		{
			/* 再生先が無ければ何もしない。*/
			if (pEffectList_ == nullptr)
				return;

			/* 表に載っていない通知では何も再生しない。*/
			const auto iterator = EFFECT_SETTING_TABLE.find(static_cast<uint8_t>(stEvent.enType_));
			if (iterator == EFFECT_SETTING_TABLE.end())
				return;

			/* 弱点(頭)への命中だけは、同じ血しぶきを大きく長く出す。*/
			if (stEvent.enType_ == nsEvent::EnGameEvent::BulletHit)
			{
				if (!nsData::GraphicsSetting::Get().GetVideo().IsON(nsData::VideoItem::BloodEffect))
					return;
			}

			/* 弱点(頭)への命中だけは、同じ血しぶきを大きく長く出す。*/
			const bool bIsCriticalHit = (stEvent.enType_ == nsEvent::EnGameEvent::BulletHit) && stEvent.bIsCritical_;

			/* 乱射時の銃口閃光は間引く（Effekseer エミッタ生成が重い）。*/
			if (stEvent.enType_ == nsEvent::EnGameEvent::WeaponFired)
			{
				/* 前回の閃光から最小間隔に満たなければ再生を省く。*/
				const float fNow = g_gameTime->GetTotalTime();
				if (fLastMuzzleFlashTime_ >= 0.0f && (fNow - fLastMuzzleFlashTime_) < MUZZLE_FLASH_MIN_INTERVAL)
					return;

				/* 次回の間引き判定用に今回の再生時刻を記録する。*/
				fLastMuzzleFlashTime_ = fNow;
			}

			/* 設定に従ってエフェクトを再生する。*/
			const EffectPlaySetting& stSetting = bIsCriticalHit ? CRITICAL_HIT_SETTING : iterator->second;
			const Quaternion qRotation = stSetting.bUseDirection_ ? MakeRotationFromDirection(stEvent.vDirection_) : Quaternion::Identity;
			pEffectList_->PlayEffect(stSetting.enID_, stEvent.vPosition_, qRotation, Vector3::One * stSetting.fScale_, stSetting.fLifeTime_);
		}
	}
}
