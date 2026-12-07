#include "stdafx.h"
#include "Pickup.h"
#include "Src/System/GamePause.h"
#include "Src/System/ModelBounds.h"
#include "Src/Data/WeaponStatusTable.h"
#include "Src/Actor/Character/Player/Player.h"
#include "Src/Sound/Types.h"
#include "Src/System/RayTest/RaycastQuery.h"
#include <algorithm>

namespace
{
	const char* sPickupModelPath_ = "Assets/modelData/preset/VolumePointLight.tkm";	//! 仮モデル(発光球)。
	const float kPickupRange = 120.0f;		//! 拾える距離。
	const float kPickupHeight = 40.0f;		//! 目立つよう少し浮かせる高さ。
	const float kSpinSpeed = 1.5f;			//! 回転の速さ(ラジアン/秒)。

	/**
	 * @brief 物資の種類ごとの表示サイズを返す。
	 * @param enType 物資の種類。
	 * @return 表示サイズ。
	 */
	float GetPickupScale(nsApp::nsItem::EnPickupType enType)
	{
		/* 弾薬は数が多いので小さめ、回復は目立つよう大きめにする。*/
		switch (enType)
		{
		case nsApp::nsItem::EnPickupType::Medkit:
			return 26.0f;

		case nsApp::nsItem::EnPickupType::PipeBomb:
			return 20.0f;

		case nsApp::nsItem::EnPickupType::Pills:
		case nsApp::nsItem::EnPickupType::Adrenaline:
			/* 瓶や注射器なので小さめ。*/
			return 16.0f;

		default:
			return 22.0f;
		}
	}
}

namespace nsApp
{
	namespace nsItem
	{
		Pickup::~Pickup()
		{
			if (!bRelic_)
				return;

			g_renderingEngine->SetAtmosphere(nullptr, 0.0f);
			if (pRelicSound_ != nullptr)
			{
				DeleteGO(pRelicSound_);
			}
		}


		void Pickup::SetupWeapon(nsWeapon::EnWeaponType enWeaponType, const Vector3& vPosition, int iLoaded, int iReserve)
		{
			enType_ = EnPickupType::Weapon;
			enWeaponType_ = enWeaponType;
			vPosition_ = vPosition;
			iLoadedAmmo_ = iLoaded;
			iReserveAmmo_ = iReserve;
		}

		void Pickup::RestoreWeaponAmmo(nsWeapon::Weapon& weapon) const
		{
			if (iLoadedAmmo_ >= 0 && iReserveAmmo_ >= 0)
				weapon.RestoreAmmo(iLoadedAmmo_, iReserveAmmo_);
		}

		void Pickup::SetupValpurgisRelic(const Vector3& position)
		{
			SetupWeapon(nsWeapon::EnWeaponType::DualHandgun, position);
			bRelic_ = true;
		}


		bool Pickup::AdvanceRelicHold(const Vector3& playerPosition, bool held, float dt)
		{
			const bool bInReach = (vPosition_ - playerPosition).Length() <= nsActor::Valpurgis::GetRelicPickupRadius(); // レリックを拾える距離まで近づいたか。
			const Vector3 height(0.0f, kPickupHeight, 0.0f); // 壁越しの拾得を防ぐレイを床面から上げる量。
			if (!held || !bInReach || nsSystem::RaycastQuery().Trace(playerPosition + height, vPosition_ + height).bHit_)
			{
				ResetRelicHold();
				return false;
			}

			relicHold_ += dt;
			return relicHold_ >= nsActor::Valpurgis::GetRelicHoldDuration();
		}


		float Pickup::GetRelicHoldRatio() const
		{
			return std::clamp(relicHold_ / nsActor::Valpurgis::GetRelicHoldDuration(), 0.0f, 1.0f);
		}


		void Pickup::UpdateRelicAura(float dt)
		{
			auto* player = FindGO<nsActor::Player>("player"); // レリックの気配を感じる操作プレイヤー。
			const float radius = nsActor::Valpurgis::GetRelicAuraRadius(); // レリックの演出が届く半径。
			const bool bAlive = player != nullptr && player->GetLifeState() == nsActor::EnLifeState::Alive; // レリックの演出を有効にする生存中のプレイヤーがいるか。
			const float distance = bAlive ? (vPosition_ - player->GetPosition()).Length() : radius; // レリックと生存中のプレイヤーの距離。
			const float proximity = bAlive ? std::clamp(1.0f - distance / radius, 0.0f, 1.0f) : 0.0f; // レリックへの近さ（0〜1）。
			const float aura = proximity * proximity * (3.0f - 2.0f * proximity); // 距離による演出の強さを滑らかに変化させる係数。
			if (!bAlive)
				ResetRelicHold();

			if (aura > 0.0f && pRelicSound_ == nullptr)
			{
				pRelicSound_ = NewGO<SoundSource>(0);
				pRelicSound_->Init(enSoundKind_ValpurgisHeartbeat);
				pRelicSound_->Play(true);
			}
			if (pRelicSound_ != nullptr && pRelicSound_->IsPlaying())
				pRelicSound_->SetVolume(aura * g_soundEngine->GetSeVolume() * 0.75f);

			StageLightRender* fog = nullptr; // 周辺へ描画する瘴気。演出が有効な場合だけ設定する。
			if (pRelicFog_ != nullptr && pRelicFog_->IsValid() && aura > 0.0f)
			{
				fog = pRelicFog_.get();
				relicTime_ += dt;
				auto& emitter = relicEmitters_.front(); // レリックの中心から瘴気を出す発生源。
				emitter.params.y = 36.0f + aura * 144.0f;
				emitter.colorA.w = aura * 0.65f;
				fog->SetTime(relicTime_);
				fog->SetEmitters(relicEmitters_);
			}
			g_renderingEngine->SetAtmosphere(fog, aura);
			stModel_.SetRimLight(aura * 0.8f, 2.0f, Vector3(0.32f, 0.03f, 0.56f));
		}


		bool Pickup::Start()
		{
			if (enType_ == EnPickupType::Weapon)
				InitWeaponModel();
			else
				InitItemModel();

			/* 地面に埋まって見えなくならないよう、少し浮かせた位置へ置く。*/
			ApplyModelTransform();

			if (bRelic_)
			{
				pRelicFog_ = std::make_unique<StageLightRender>();
				RenderTarget& target = g_renderingEngine->GetMainRenderTarget(); // レリックの霧を重ねる描画先。
				if (pRelicFog_->Init(1, target.GetColorBufferFormat(), target.GetDepthBufferFormat()))
				{
					auto& settings = pRelicFog_->GetSettings(); // 霧の強さと色を更新する描画設定。
					settings.drawBackdrop = false;
					settings.drawFloor = false;
					settings.drawWall = false;
					settings.poolIntensity = 0.0f;
					relicEmitters_.resize(1);
					auto& emitter = relicEmitters_.front(); // レリックの中心から瘴気を出す発生源。
					emitter.position = { vPosition_.x, vPosition_.y + 4.0f, vPosition_.z };
					emitter.extent = { 220.0f, 5.0f, 220.0f };
					emitter.duration = 100000.0f;
					emitter.colorA = { 0.13f, 0.015f, 0.26f, 0.0f };
					emitter.colorB = { 0.36f, 0.025f, 0.55f, 1.0f };
					emitter.params = { StageLightRender::EFFECT_FOG, 0.0f, 28.0f, 76.0f };
					emitter.launch = { 0.8f, 0.0f, 0.6f, 0.0f };
				}
			}
			return true;
		}


		void Pickup::InitItemModel()
		{
			/* 仮モデル(発光球)。種類で大きさだけ変える。*/
			const float fScale = GetPickupScale(enType_);
			stModel_.Init(sPickupModelPath_, nullptr, 0, enModelUpAxisY);
			stModel_.SetScale(Vector3(fScale, fScale, fScale));
			vModelOffset_ = Vector3::Zero;
		}


		void Pickup::InitWeaponModel()
		{
			/* 落ちている銃は、その銃のモデルをそのまま使う(手に持たせるときと同じ実寸)。*/
			const nsWeapon::WeaponStatus& stStatus = nsData::WeaponStatusTable::Get(enWeaponType_);
			stModel_.Init(stStatus.pModelPath_, nullptr, 0, enModelUpAxisZ);

			/*
			 * 銃のモデルは原点が中心に無く、基準の大きさも銃ごとに違う。
			 * 頂点から測って、手に持たせたときの長さ(handLength)に合わせ、中心が置き場所に来るようにする。
			 */
			const nsSystem::ModelBounds stBounds = nsSystem::MeasureModelBounds(stModel_.GetModel());
			const float fLongest = stBounds.GetLongestEdge();
			const float fScale = (fLongest > 0.0001f) ? (stStatus.fHandLength_ / fLongest) : 1.0f;

			stModel_.SetScale(Vector3(fScale, fScale, fScale));
			vModelOffset_ = stBounds.GetCenter() * fScale;
		}


		void Pickup::ApplyModelTransform()
		{
			/* 回転は落ちているのが分かるよう、その場で回し続けているぶん。*/
			Quaternion qRotation;
			qRotation.SetRotationY(fSpinAngle_);

			/* 原点のズレは回転に合わせて回してから打ち消す。*/
			Vector3 vOffset = vModelOffset_;
			qRotation.Apply(vOffset);

			Vector3 vViewPos = vPosition_;
			vViewPos.y += kPickupHeight;
			vViewPos -= vOffset;

			stModel_.SetPosition(vViewPos);
			stModel_.SetRotation(qRotation);
			stModel_.Update();
		}


		void Pickup::Update()
		{
			/* ポーズ中は動かさない。*/
			if (nsSystem::IsGamePaused())
			{
				ResetRelicHold();
				if (pRelicSound_ != nullptr && pRelicSound_->IsPlaying())
					pRelicSound_->SetVolume(0.0f);
				if (bRelic_ && nsSystem::IsCinematicActive())
					g_renderingEngine->SetAtmosphere(nullptr, 0.0f);
				return;
			}

			/* 落ちているのが分かるよう、その場で回し続ける。*/
			const float dt = g_gameTime->GetFrameDeltaTime(); // レリック演出を進める1フレームの時間。
			fSpinAngle_ += kSpinSpeed * dt;
			if (bRelic_)
				UpdateRelicAura(dt);

			/* 進めた角度をモデルへ反映する。*/
			ApplyModelTransform();
		}


		void Pickup::Render(RenderContext& rc)
		{
			/* 落ちている物資を描画する。*/
			stModel_.Draw(rc);
		}


		bool Pickup::IsInRange(const Vector3& vPlayerPosition) const
		{
			/* 高さは見ずに、水平の距離だけで判定する。*/
			Vector3 vDiff = vPosition_ - vPlayerPosition;
			vDiff.y = 0.0f;

			/* 拾える距離の内側にいるかを返す。*/
			return vDiff.Length() <= kPickupRange;
		}
	}
}
