#include "stdafx.h"
#include "InGameHud.h"
#include "Src/Actor/Character/Player/Player.h"
#include "Weapon.h"
#include "Src/System/GamePause.h"
#include "Src/Event/EventBus.h"
#include "Src/Item/Pickup.h"
#include "Src/Input/InputGuideText.h"
#include "Src/Sound/SoundManager.h"
#include <algorithm>
#include <cstdio>

namespace
{
	const Vector3 vCrosshairCenter_ = { -6.0f, 10.0f, 0.0f };	//! クロスヘアの中心(文字の見た目を合わせた微調整込み)。
	const float fCrosshairBaseGap_ = 10.0f;					//! 拡散が無いときの、中心から各線までの距離。
	const float fCrosshairSpreadScale_ = 900.0f;				//! 拡散角(ラジアン)を画面上の開き量へ変換する倍率。
	const float fCrosshairMaxGap_ = 90.0f;					//! クロスヘアが開く上限。
	const Vector3 vHpPos_ = { -900.0f, -450.0f, 0.0f };		//! HP(左下)。
	const Vector3 vAmmoPos_ = { 430.0f, -470.0f, 0.0f };		//! 弾数(右下)。予備弾も出すので長くなり、右端からはみ出さない位置にしている。
	const Vector3 vObjectivePos_ = { -420.0f, 500.0f, 0.0f };	//! 目標(上)。
	const Vector3 vItemPos_ = { -330.0f, -440.0f, 0.0f };		//! アイテムスロット(下・中央)。
	const Vector3 vStatusPos_ = { -420.0f, 140.0f, 0.0f };	//! 状態(中央やや上)。
	const Vector3 vBuffPos_ = { -900.0f, -400.0f, 0.0f };		//! 効いている効果(HPの上)。
	const Vector3 vHealTextPos_ = { -110.0f, -60.0f, 0.0f };	//! 回復中の文字(クロスヘアの下)。
	const float fHudFontScale_ = 0.8f;						//! 通常表示の大きさ。
	const float fStatusFontScale_ = 2.0f;					//! 状態表示の大きさ。
	const Vector3 vPausePos_ = { -340.0f, 40.0f, 0.0f };		//! ポーズ表示(中央やや上)。
	const float fPauseFontScale_ = 1.3f;					//! ポーズ表示の大きさ。
	const Vector3 vHitMarkerPos_ = { -14.0f, 18.0f, 0.0f };	//! ヒットマーカー(クロスヘアへ重ねる)。
	const Vector3 vDamagePos_ = { 40.0f, 60.0f, 0.0f };		//! ダメージ数値(クロスヘアの右上)。
	const float fHitMarkerScale_ = 1.4f;					//! ヒットマーカーの大きさ。
	const float fDamageScale_ = 1.0f;						//! ダメージ数値の大きさ。
	const float fHitMarkerLifeTime_ = 0.12f;				//! ヒットマーカーの表示時間(秒)。

	/*
	 * 弱点(頭)に当てたときは、普通の命中とはっきり差をつける。
	 * 数値は出さない方針なので、印の大きさ・形・色・残る長さで伝える。
	 */
	const wchar_t* sHitMarkerText_ = L"X";					//! 命中の印。
	/*
	 * 弱点に当てた印。普通の命中と形で区別する。
	 * ※フォントに無い文字を渡すと SpriteFont が例外を投げて落ちる。
	 *   新しい記号を使うときは、すでに画面に出ている文字に寄せること。
	 */
	const wchar_t* sCriticalMarkerText_ = L"[X]";				//! 弱点に当てた印。
	const Vector3 vCriticalMarkerPos_ = { -46.0f, 22.0f, 0.0f };	//! 弱点の印の位置(大きくなるぶん左へずらして中央に合わせる)。
	const float fCriticalMarkerScale_ = 2.1f;				//! 弱点の印の大きさ。
	const float fCriticalMarkerLifeTime_ = 0.35f;			//! 弱点の印の表示時間(秒)。普通の命中より長く残す。
	const float fDamageLifeTime_ = 0.6f;					//! ダメージ数値の表示時間(秒)。
	const char* sWhiteSpritePath_ = "Assets/sprite/white.dds";	//! 幕やバーに使う白い画像(色を掛けて使う)。
	constexpr float SLIDE_TRAIL_LIFETIME = 0.22f; //! 軌跡を採取してから残像が消えるまでの時間（秒）。
	constexpr float SLIDE_TRAIL_PERIOD = 0.018f; //! 軌跡を採取する間隔（秒）。

	constexpr float AWAKENING_FLASH_DURATION = 0.42f; //! 解放発動時の画面効果が減衰する時間（秒）。
	const Vector3 vAwakeningBarPos_ = { -420.0f, 379.0f, 0.0f }; //! 解放ゲージを置く画面座標。
	const Vector4 vAwakeningBarColor_ = { 0.62f, 0.35f, 0.92f, 0.95f }; //! 蓄積中の解放ゲージの色。
	const Vector4 vAwakeningReadyColor_ = { 1.0f, 0.80f, 0.45f, 1.0f }; //! 発動可能になったときの解放ゲージの色。
	const Vector4 vAwakeningActiveColor_ = { 0.88f, 0.63f, 1.0f, 1.0f }; //! 発動後の残り時間を表示する解放ゲージの色。

	const float fDamageFlashTime_ = 0.35f;					//! 被弾したときに赤い幕を出す時間(秒)。
	const float fDamageFlashAlpha_ = 0.45f;					//! 被弾した瞬間の赤い幕の濃さ。

	/* 表示に使う色。RGBA。*/
	const Vector4 vWhiteColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };		//! 白(クロスヘア・弾数・通常の命中)。
	const Vector4 vHpColor_ = { 0.6f, 1.0f, 0.6f, 1.0f };			//! HP表示の薄緑。
	const Vector4 vHpLowColor_ = { 1.0f, 0.55f, 0.45f, 1.0f };		//! 足を引きずるほど減ったときのHP表示の赤。
	const Vector4 vObjectiveColor_ = { 1.0f, 0.9f, 0.4f, 1.0f };	//! 目標表示の黄。
	const Vector4 vItemColor_ = { 0.6f, 0.9f, 1.0f, 1.0f };			//! アイテム表示の水色。
	const Vector4 vStatusColor_ = { 1.0f, 0.3f, 0.3f, 1.0f };		//! ダウン表示の赤。
	const Vector4 vBuffColor_ = { 1.0f, 0.85f, 0.3f, 1.0f };		//! アドレナリン表示の橙。
	const Vector4 vHealTextColor_ = { 0.6f, 1.0f, 0.7f, 1.0f };		//! 回復中の文字の緑。
	const Vector4 vPauseColor_ = { 1.0f, 0.95f, 0.4f, 1.0f };		//! ポーズ表示の黄。
	const Vector4 vCriticalMarkerColor_ = { 1.0f, 0.8f, 0.1f, 1.0f };	//! 弱点に当てた印の濃い黄。
	const Vector4 vCriticalDamageColor_ = { 1.0f, 0.85f, 0.2f, 1.0f };	//! 弱点のダメージ数値の色。

	/* 体力バー。本家と同じく左下に横長で置き、恒久HPの右へ一時体力を続けて描く。*/
	const Vector3 vHealthBarPos_ = { -900.0f, -480.0f, 0.0f };	//! 体力バーの左端。
	const float fHealthBarWidth_ = 420.0f;						//! 体力バーの幅(最大HPぶん)。
	const float fHealthBarHeight_ = 18.0f;						//! 体力バーの高さ。
	const Vector2 vBarPivotLeft_ = { 0.0f, 0.5f };				//! バーの基準点を左端に置く(幅を縮めても左端が動かない)。
	const Vector4 vBarBackColor_ = { 0.05f, 0.05f, 0.05f, 0.6f };	//! バーの下地の黒。
	const Vector4 vHealthMainColor_ = { 0.35f, 0.85f, 0.35f, 0.95f };	//! 恒久HPの緑。
	const Vector4 vHealthLowColor_ = { 0.9f, 0.3f, 0.25f, 0.95f };		//! 足を引きずるほど減った恒久HPの赤。
	const Vector4 vHealthTempColor_ = { 0.9f, 0.9f, 0.75f, 0.85f };		//! 一時体力の薄い黄白。時間で減っていくのが見て分かる。

	/* メディキットの進行バー。クロスヘアの下に出す。*/
	const Vector3 vHealBarPos_ = { -150.0f, -90.0f, 0.0f };	//! 進行バーの左端。
	const float fHealBarWidth_ = 300.0f;						//! 進行バーの幅。
	const float fHealBarHeight_ = 12.0f;						//! 進行バーの高さ。
	const Vector4 vHealBarColor_ = { 0.5f, 1.0f, 0.6f, 0.95f };	//! 進行バーの中身の緑。

	const float fCrosshairScale_ = 0.7f;				//! クロスヘアの線の大きさ。
	const float fOverlayWidth_ = 1920.0f;				//! 幕の幅(画面いっぱいに広げる)。
	const float fOverlayHeight_ = 1080.0f;				//! 幕の高さ。
	const float fPulseCenter_ = 0.5f;					//! sin波(-1〜1)を0〜1へ均すための中心と振れ幅。
	const Vector3 vOverlayColor_ = { 1.0f, 0.0f, 0.0f };	//! 被弾の幕の色(赤)。濃さは別に掛ける。
	const Vector4 vGrayOverlayColor_ = { 0.45f, 0.45f, 0.45f, 0.35f };	//! 白黒のときに重ねる灰色の幕。色が抜けた感じを出す。
	const Vector4 vDualFlashColor_ = { 0.09f, 0.01f, 0.14f, 0.9f };	//! 二丁持ちになった瞬間に画面全体を沈める幕(紫がかった黒。禁忌の武器らしく、光ではなく闇に沈めて戻す。w は一番濃いとき)。
	const float fLowHpRate_ = 0.35f;						//! この割合を下回ると画面が脈打ち始める。
	const float fLowHpPulseSpeed_ = 4.0f;					//! 脈打つ速さ。
	const float fLowHpMaxAlpha_ = 0.30f;					//! 脈打つときの赤の濃さの上限。
	/*
	 * ダメージ数値を表示するか。
	 * 本作は L4D2 を基盤にしているため、数値表示は画面の雰囲気に合わない。
	 * 実装は残しつつ、今は表示しない方針にしている。
	 */
	const bool bShowDamageNumber_ = false;


	/**
	 * @brief 左端を基準にした横バーを用意する。
	 * @param stSprite 用意するスプライト。
	 * @param vPos     左端の位置。
	 * @param fWidth   幅(いっぱいのとき)。
	 * @param fHeight  高さ。
	 * @param vColor   色。
	 */
	void SetupBar(SpriteRender& stSprite, const Vector3& vPos, float fWidth, float fHeight, const Vector4& vColor)
	{
		stSprite.Init(sWhiteSpritePath_, fWidth, fHeight);
		stSprite.SetPivot(vBarPivotLeft_);
		stSprite.SetPosition(vPos);
		stSprite.SetMulColor(vColor);
		stSprite.Update();
	}


	/**
	 * @brief 横バーの長さを割合で決める。0で消える。
	 * @param stSprite 長さを変えるバー。
	 * @param fRate    0〜1の割合。
	 */
	void SetBarRate(SpriteRender& stSprite, float fRate)
	{
		if (fRate < 0.0f)
			fRate = 0.0f;

		if (fRate > 1.0f)
			fRate = 1.0f;

		stSprite.SetScale(Vector3(fRate, 1.0f, 1.0f));
		stSprite.Update();
	}


	/**
	 * @brief 即効アイテムの表示名を返す。
	 * @param enItem 即効アイテム。
	 * @return 表示名。持っていなければ "--"。
	 */
	const wchar_t* GetQuickItemName(nsApp::nsActor::EnQuickItem enItem)
	{
		switch (enItem)
		{
		case nsApp::nsActor::EnQuickItem::Pills:
			return L"PILLS";

		case nsApp::nsActor::EnQuickItem::Adrenaline:
			return L"ADRENALINE";

		default:
			return L"--";
		}
	}
}

namespace nsApp
{
	namespace nsUI
	{
		bool InGameHud::Start()
		{
			/* クロスヘアの4本線。位置は毎フレーム拡散に応じて動かす。*/
			const wchar_t* aCrosshairText[4] = { L"|", L"|", L"-", L"-" };
			for (int i = 0; i < 4; i++)
			{
				aCrosshair_[i].SetScale(fCrosshairScale_);
				aCrosshair_[i].SetColor(vWhiteColor_);
				aCrosshair_[i].SetText(aCrosshairText[i]);
			}

			/* HP(左下・緑寄り)。*/
			stHpText_.SetPosition(vHpPos_);
			stHpText_.SetScale(fHudFontScale_);
			stHpText_.SetColor(vHpColor_);
			stHpText_.SetText(wcHp_);

			/* 体力バー(HPの文字の下)。下地→恒久HP→一時体力の順に重ねる。*/
			SetupBar(stHealthBarBack_, vHealthBarPos_, fHealthBarWidth_, fHealthBarHeight_, vBarBackColor_);
			SetupBar(stHealthBarMain_, vHealthBarPos_, fHealthBarWidth_, fHealthBarHeight_, vHealthMainColor_);
			SetupBar(stHealthBarTemp_, vHealthBarPos_, fHealthBarWidth_, fHealthBarHeight_, vHealthTempColor_);

			/* 効いている効果(アドレナリン)。通常時は空。*/
			stBuffText_.SetPosition(vBuffPos_);
			stBuffText_.SetScale(fHudFontScale_);
			stBuffText_.SetColor(vBuffColor_);
			stBuffText_.SetText(wcBuff_);

			/* 弾数(右下)。*/
			stAmmoText_.SetPosition(vAmmoPos_);
			stAmmoText_.SetScale(fHudFontScale_);
			stAmmoText_.SetColor(vWhiteColor_);
			stAmmoText_.SetText(wcAmmo_);

			/* 目標(上・固定文言)。*/
			stObjective_.SetPosition(vObjectivePos_);
			stObjective_.SetScale(fHudFontScale_);
			stObjective_.SetColor(vObjectiveColor_);
			stObjective_.SetText(L"OBJECTIVE: REACH THE SAFE ROOM");

			stValpurgisText_.SetPosition(-420.0f, 439.0f, 0.0f);
			stValpurgisText_.SetScale(fHudFontScale_ * 0.8f);
			stValpurgisText_.SetColor(0.96f, 0.8f, 1.0f, 1.0f);
			stValpurgisText_.SetisDrawShadow(true);
			stValpurgisText_.SetText(L"");

			stAwakeningText_.SetPosition(-420.0f, 405.0f, 0.0f);
			stAwakeningText_.SetScale(fHudFontScale_ * 0.69f);
			stAwakeningText_.SetisDrawShadow(true);
			stAwakeningText_.SetText(L"");
			SetupBar(stAwakeningBarBack_, vAwakeningBarPos_, 270.0f, 5.0f, vBarBackColor_);
			SetupBar(stAwakeningBarFill_, vAwakeningBarPos_, 270.0f, 5.0f, vAwakeningBarColor_);
			stAwakeningOverlay_.Init(sWhiteSpritePath_, fOverlayWidth_, fOverlayHeight_);
			stAwakeningOverlay_.SetMulColor({ 0.38f, 0.12f, 0.62f, 0.0f });
			stAwakeningOverlay_.Update();

			/* アイテムスロット(下・中央)。*/
			stItemText_.SetPosition(vItemPos_);
			stItemText_.SetScale(fHudFontScale_);
			stItemText_.SetColor(vItemColor_);
			stItemText_.SetText(wcItem_);

			/* 状態(ダウン等。通常時は空・赤)。*/
			stStatusText_.SetPosition(vStatusPos_);
			stStatusText_.SetScale(fStatusFontScale_);
			stStatusText_.SetColor(vStatusColor_);
			stStatusText_.SetText(wcStatus_);

			/* メディキットを使っている間の文字と進行バー(通常時は空)。*/
			stHealText_.SetPosition(vHealTextPos_);
			stHealText_.SetScale(fHudFontScale_);
			stHealText_.SetColor(vHealTextColor_);
			stHealText_.SetText(L"");
			SetupBar(stHealBarBack_, vHealBarPos_, fHealBarWidth_, fHealBarHeight_, vBarBackColor_);
			SetupBar(stHealBarFill_, vHealBarPos_, fHealBarWidth_, fHealBarHeight_, vHealBarColor_);
			SetBarRate(stHealBarBack_, 0.0f);
			SetBarRate(stHealBarFill_, 0.0f);

			/* ポーズ表示(中央・通常時は空)。*/
			stPauseText_.SetPosition(vPausePos_);
			stPauseText_.SetScale(fPauseFontScale_);
			stPauseText_.SetColor(vPauseColor_);
			stPauseText_.SetText(L"");

			/* 被弾したときに画面へ重ねる赤い幕。最初は透明にしておく。*/
			stDamageOverlay_.Init(sWhiteSpritePath_, fOverlayWidth_, fOverlayHeight_);
			stDamageOverlay_.SetMulColor({ vOverlayColor_.x, vOverlayColor_.y, vOverlayColor_.z, 0.0f });
			stDamageOverlay_.Update();

			/* 白黒のときに重ねる灰色の幕。最初は透明。*/
			stGrayOverlay_.Init(sWhiteSpritePath_, fOverlayWidth_, fOverlayHeight_);
			stGrayOverlay_.SetMulColor({ vGrayOverlayColor_.x, vGrayOverlayColor_.y, vGrayOverlayColor_.z, 0.0f });
			stGrayOverlay_.Update();

			/* 二丁持ちになった瞬間に画面全体を紫がかった黒に沈める幕。最初は透明。*/
			stDualFlashOverlay_.Init(sWhiteSpritePath_, fOverlayWidth_, fOverlayHeight_);
			stDualFlashOverlay_.SetMulColor({ vDualFlashColor_.x, vDualFlashColor_.y, vDualFlashColor_.z, 0.0f });
			stDualFlashOverlay_.Update();

			/* ヒットマーカー(通常時は空)。*/
			stHitMarker_.SetPosition(vHitMarkerPos_);
			stHitMarker_.SetScale(fHitMarkerScale_);
			stHitMarker_.SetText(L"");

			/* ダメージ数値(通常時は空)。*/
			stDamageText_.SetPosition(vDamagePos_);
			stDamageText_.SetScale(fDamageScale_);
			stDamageText_.SetText(wcDamage_);

			SetupBar(relicHoldBack_, { -100.0f, -110.0f, 0.0f }, 200.0f, 4.0f, vBarBackColor_);
			SetupBar(relicHoldFill_, { -100.0f, -110.0f, 0.0f }, 200.0f, 4.0f, { 0.9f, 0.15f, 0.23f, 0.95f });
			for (int i = 0; i < TRAIL_COUNT; ++i)
			{
				speedLines_[i].Init(sWhiteSpritePath_, 150.0f, 2.0f);
				afterimages_[i].Init(sWhiteSpritePath_, 76.0f, 156.0f, "Assets/shader/ValpurgisAfterimage.fx");
			}

			/* 命中の通知を受け取れるよう購読する。*/
			nsEvent::EventBus* pBus = FindGO<nsEvent::EventBus>("eventBus");
			if (pBus != nullptr)
				pBus->Subscribe(this);

			return true;
		}


		InGameHud::~InGameHud()
		{
			if (pMiasmaSound_ != nullptr)
				DeleteGO(pMiasmaSound_);
		}


		void InGameHud::Update()
		{
			/* プレイヤーを取得する。いなければ表示を空にする。*/
			nsActor::Player* pPlayer = FindGO<nsActor::Player>("player");
			if (pPlayer == nullptr)
			{
				UpdateMiasmaSound(false);
				showAwakeningHud_ = false;
				awakeningFlash_ = 0.0f;
				wcHp_[0] = L'\0';
				wcAmmo_[0] = L'\0';
				wcStatus_[0] = L'\0';
				stHpText_.SetText(wcHp_);
				stAmmoText_.SetText(wcAmmo_);
				stStatusText_.SetText(wcStatus_);
				stValpurgisText_.SetText(L"");
				stHitMarker_.SetText(L"");
				return;
			}

			const float dt = nsSystem::IsGamePaused() ? 0.0f : g_gameTime->GetFrameDeltaTime(); // ポーズで演出を止めるための経過時間。
			fValpurgisKillSoundCooldown_ = (std::max)(0.0f, fValpurgisKillSoundCooldown_ - dt);
			UpdateSlideEffects(*pPlayer, dt);
			UpdateAwakeningHud(*pPlayer, dt);
			const auto& weaponEffects = pPlayer->GetValpurgis(); // 瘴気の表示と音に使う武器の状態。
			const bool bMiasmaVisible = weaponEffects.GetGraceRemaining() <= 0.0f && weaponEffects.GetMiasmaOverlay() > 0.0f; // 猶予が終わり瘴気が出ているか。
			UpdateMiasmaSound(dt > 0.0f && pPlayer->IsValpurgisEquipped() && bMiasmaVisible);
			const auto* relic = FindGO<nsItem::Pickup>("valpurgisRelic"); // 取得進捗をHUDに表示するレリック。
			relicHoldRatio_ = relic != nullptr && !relic->IsDead() && dt > 0.0f ? relic->GetRelicHoldRatio() : 0.0f;
			SetBarRate(relicHoldFill_, relicHoldRatio_);

			/* 体力。*/
			UpdateHealthBar(pPlayer);
			UpdateHealBar(pPlayer);
			UpdateStatusText(pPlayer);
			UpdateOverlay(pPlayer);

			stValpurgisText_.SetText(L"");
			if (pPlayer->IsValpurgisEquipped() && pPlayer->GetLifeState() == nsActor::EnLifeState::Alive)
			{
				const nsActor::Valpurgis& valpurgis = pPlayer->GetValpurgis(); // スライド残数と回避状態を描画する武器の状態。
				wchar_t text[128]; // ヴァルプルギスの状態表示を組み立てる一時バッファ。
				const wchar_t* state = L""; // 回避や集中射撃などの状態表示。
				if (valpurgis.IsDodgeConfirmed())
					state = L"   ジャスト回避";
				else if (valpurgis.IsDodging())
					state = L"   回避中";
				else if (valpurgis.IsFireFocused())
					state = L"   集中射撃";
				else if (valpurgis.IsMiasmaPaused())
					state = L"   瘴気停止";

				const float charges = valpurgis.GetCharges() + valpurgis.GetChargeFraction(); // 次回分の回復進捗を含むスライド残数。
				const int maxCharges = valpurgis.GetMaxCharges(); // スライド残数の上限。
				const float grace = valpurgis.GetGraceRemaining(); // 瘴気の猶予時間（秒）。
				if (valpurgis.IsAwakened())
					swprintf_s(text, L"双魔銃《ヴァルプルギス》   スライド無制限%ls", state);
				else if (state[0] == L'\0' && grace > 0.0f)
					swprintf_s(text, L"双魔銃《ヴァルプルギス》   スライド %.1f/%d   猶予 %.0f秒", charges, maxCharges, ceilf(grace));
				else
					swprintf_s(text, L"双魔銃《ヴァルプルギス》   スライド %.1f/%d%ls", charges, maxCharges, state);
				stValpurgisText_.SetText(text);
			}

			/* 弾数(リロード中は表示を切り替える)。武器名(narrow)は %hs で埋め込む。*/
			nsWeapon::Weapon* pWeapon = pPlayer->GetEquippedWeapon();
			if (pWeapon != nullptr)
			{
				if (pWeapon->IsReloading())
					swprintf_s(wcAmmo_, L"%hs  RELOADING", pWeapon->GetName());
				else
					/* サブ武器は予備弾が無限なので、数の代わりに印を出す。*/
					if (pWeapon->IsInfiniteReserve())
						swprintf_s(wcAmmo_, L"%hs  %d / --", pWeapon->GetName(), pWeapon->GetCurrentAmmo());
					else
						swprintf_s(wcAmmo_, L"%hs  %d / %d", pWeapon->GetName(), pWeapon->GetCurrentAmmo(), pWeapon->GetReserveAmmo());
			}
			else
			{
				wcAmmo_[0] = L'\0';
			}
			stAmmoText_.SetText(wcAmmo_);

			/* アイテムスロット。本家の並び(3投擲/4メディキット/5即効)で出す。*/
			swprintf_s(wcItem_, L"[3] PIPE BOMB x%d    [4] MEDKIT x%d    [5] %s",
				pPlayer->GetPipeBombCount(), pPlayer->GetMedkitCount(), GetQuickItemName(pPlayer->GetQuickItem()));
			stItemText_.SetText(wcItem_);

			/* クロスヘア。*/
			UpdateCrosshair(pPlayer);

			/* 命中の手応えを時間で消す。*/
			const float fDeltaTime = dt; // 命中マーカーとダメージ表示の経過時間。
			if (fHitMarkerTimer_ > 0.0f)
				fHitMarkerTimer_ -= fDeltaTime;
			if (fDamageTimer_ > 0.0f)
				fDamageTimer_ -= fDeltaTime;

			/*
			 * 表示中だけ命中の印を出す。
			 * 弱点(頭)は、形・大きさ・色・残る長さの4つを変えて普通の命中と区別する。
			 * 色だけだと一瞬すぎて気づけないため。
			 */
			if (fHitMarkerTimer_ > 0.0f)
			{
				if (bLastHitCritical_)
				{
					stHitMarker_.SetText(sCriticalMarkerText_);
					stHitMarker_.SetPosition(vCriticalMarkerPos_);
					stHitMarker_.SetScale(fCriticalMarkerScale_);
					stHitMarker_.SetColor(vCriticalMarkerColor_);
				}
				else
				{
					stHitMarker_.SetText(sHitMarkerText_);
					stHitMarker_.SetPosition(vHitMarkerPos_);
					stHitMarker_.SetScale(fHitMarkerScale_);
					stHitMarker_.SetColor(vWhiteColor_);
				}
			}
			else
				stHitMarker_.SetText(L"");

			if (fDamageTimer_ <= 0.0f)
				stDamageText_.SetText(L"");
		}


		void InGameHud::UpdateHealthBar(const nsActor::Player* pPlayer)
		{
			const int iMaxHP = pPlayer->GetMaxHP();
			const int iMainHP = pPlayer->GetCurrentHP();
			const int iTempHP = pPlayer->GetTempHP();

			/* 数字は合計で出す。一時体力があるときは内訳も添える。*/
			if (iTempHP > 0)
				swprintf_s(wcHp_, L"HP %d  (%d +%d)", iMainHP + iTempHP, iMainHP, iTempHP);
			else
				swprintf_s(wcHp_, L"HP %d", iMainHP);
			stHpText_.SetText(wcHp_);

			/* 足を引きずるほど減っていれば、文字とバーを赤くして危険を伝える。*/
			const bool bIsLow = pPlayer->IsLimping();
			stHpText_.SetColor(bIsLow ? vHpLowColor_ : vHpColor_);
			stHealthBarMain_.SetMulColor(bIsLow ? vHealthLowColor_ : vHealthMainColor_);

			if (iMaxHP <= 0)
				return;

			/* 恒久HPのぶんを左から描く。*/
			const float fMainRate = static_cast<float>(iMainHP) / static_cast<float>(iMaxHP);
			SetBarRate(stHealthBarMain_, fMainRate);

			/* 一時体力は恒久HPの右端から続けて描く。*/
			Vector3 vTempPos = vHealthBarPos_;
			vTempPos.x += fHealthBarWidth_ * fMainRate;
			stHealthBarTemp_.SetPosition(vTempPos);
			SetBarRate(stHealthBarTemp_, static_cast<float>(iTempHP) / static_cast<float>(iMaxHP));
		}


		void InGameHud::UpdateHealBar(const nsActor::Player* pPlayer)
		{
			/* 使っていないときは何も出さない。*/
			if (!pPlayer->IsHealing())
			{
				stHealText_.SetText(L"");
				SetBarRate(stHealBarBack_, 0.0f);
				SetBarRate(stHealBarFill_, 0.0f);
				return;
			}

			stHealText_.SetText(L"HEALING...  (HOLD 4)");
			SetBarRate(stHealBarBack_, 1.0f);
			SetBarRate(stHealBarFill_, pPlayer->GetHealProgress());
		}


		void InGameHud::UpdateStatusText(const nsActor::Player* pPlayer)
		{
			/* 状態(中央・大)。ダウン中は出血残り秒と、ピストルで撃てることを伝える。*/
			switch (pPlayer->GetLifeState())
			{
			case nsActor::EnLifeState::Down:
			{
				const int iRemain = static_cast<int>(pPlayer->GetBleedOutRemain()) + 1;
				swprintf_s(wcStatus_, L"INCAPACITATED  %d   (PISTOL ONLY)", iRemain);
				break;
			}

			case nsActor::EnLifeState::Dead:
				swprintf_s(wcStatus_, L"DEAD");
				break;

			default:
				/* 白黒(次にダウンしたら死亡)は立っている間ずっと警告する。*/
				if (pPlayer->IsBlackAndWhite())
					swprintf_s(wcStatus_, L"NEXT DOWN = DEATH  (USE MEDKIT)");
				else
					wcStatus_[0] = L'\0';
				break;
			}
			stStatusText_.SetText(wcStatus_);

			/* 効いている効果。*/
			if (pPlayer->IsAdrenalineActive())
				swprintf_s(wcBuff_, L"ADRENALINE  %d", static_cast<int>(pPlayer->GetAdrenalineRemain()) + 1);
			else
				wcBuff_[0] = L'\0';
			stBuffText_.SetText(wcBuff_);
		}


		void InGameHud::UpdateOverlay(const nsActor::Player* pPlayer)
		{
			/* 被弾した赤い幕を時間で薄くする。*/
			if (fDamageFlashTimer_ > 0.0f)
				fDamageFlashTimer_ -= g_gameTime->GetFrameDeltaTime();

			/* HPが少ないほど、ゆっくり脈打たせて危険を伝える。*/
			fLowHpPulse_ += g_gameTime->GetFrameDeltaTime() * fLowHpPulseSpeed_;

			float fOverlayAlpha = 0.0f;

			/* 被弾直後の幕。*/
			if (fDamageFlashTimer_ > 0.0f)
				fOverlayAlpha = fDamageFlashAlpha_ * (fDamageFlashTimer_ / fDamageFlashTime_);

			/* 合計HPが少ないときの脈打ち。濃いほうを採用する。*/
			const int iMaxHP = pPlayer->GetMaxHP();
			if (iMaxHP > 0)
			{
				const float fHpRate = static_cast<float>(pPlayer->GetTotalHP()) / static_cast<float>(iMaxHP);
				if (fHpRate < fLowHpRate_)
				{
					/* HPが低いほど濃く、sin波で明滅させる。*/
					const float fDanger = 1.0f - (fHpRate / fLowHpRate_);
					const float fPulse = (sinf(fLowHpPulse_) * fPulseCenter_ + fPulseCenter_);
					const float fLowHpAlpha = fLowHpMaxAlpha_ * fDanger * fPulse;
					if (fLowHpAlpha > fOverlayAlpha)
						fOverlayAlpha = fLowHpAlpha;
				}
			}

			fOverlayAlpha = (std::max)({fOverlayAlpha, pPlayer->GetValpurgis().GetMiasmaOverlay(), relicHoldRatio_ * 0.55f});
			stDamageOverlay_.SetMulColor({ vOverlayColor_.x, vOverlayColor_.y, vOverlayColor_.z, fOverlayAlpha });
			stDamageOverlay_.Update();

			/* 白黒のときは色が抜けたように灰色を重ねる。*/
			const float fGrayAlpha = pPlayer->IsBlackAndWhite() ? vGrayOverlayColor_.w : 0.0f;
			stGrayOverlay_.SetMulColor({ vGrayOverlayColor_.x, vGrayOverlayColor_.y, vGrayOverlayColor_.z, fGrayAlpha });
			stGrayOverlay_.Update();

			/* 二丁持ちになった瞬間に画面を沈める濃さ(時間割りは Player が持つ)。*/
			stDualFlashOverlay_.SetMulColor({ vDualFlashColor_.x, vDualFlashColor_.y, vDualFlashColor_.z, vDualFlashColor_.w * pPlayer->GetDualFlashRate() });
			stDualFlashOverlay_.Update();
		}


		void InGameHud::UpdateCrosshair(const nsActor::Player* pPlayer)
		{
			const bool bFocused = pPlayer->IsValpurgisEquipped() && pPlayer->GetValpurgis().IsFireFocused(); // 集中射撃用のクロスヘアを表示するか。
			const Vector4 color = bFocused ? Vector4(0.81f, 0.68f, 1.0f, 1.0f) : vWhiteColor_; // 集中状態に対応するクロスヘアの色。
			for (auto& line : aCrosshair_)
				line.SetColor(color);

			/* 拡散が大きいほどクロスヘアを広げ、いまの精度が見て分かるようにする。*/
			float fGap = fCrosshairBaseGap_ + pPlayer->GetCurrentSpread() * fCrosshairSpreadScale_;
			if (fGap > fCrosshairMaxGap_)
				fGap = fCrosshairMaxGap_;

			/* 上下左右へ振り分けて配置する。*/
			Vector3 vUp = vCrosshairCenter_;
			vUp.y += fGap;
			aCrosshair_[0].SetPosition(vUp);

			Vector3 vDown = vCrosshairCenter_;
			vDown.y -= fGap;
			aCrosshair_[1].SetPosition(vDown);

			Vector3 vLeft = vCrosshairCenter_;
			vLeft.x -= fGap;
			aCrosshair_[2].SetPosition(vLeft);

			Vector3 vRight = vCrosshairCenter_;
			vRight.x += fGap;
			aCrosshair_[3].SetPosition(vRight);
		}


		void InGameHud::UpdateAwakeningHud(const nsActor::Player& player, float dt)
		{
			const auto& weapon = player.GetValpurgis(); // ゲージの値を取得するヴァルプルギスの状態。
			const bool bAlive = player.GetLifeState() == nsActor::EnLifeState::Alive; // 生存中の操作プレイヤーか。
			showAwakeningHud_ = bAlive && player.IsValpurgisEquipped() && weapon.IsAwakeningEnabled();
			if (!showAwakeningHud_)
			{
				awakeningFlash_ = 0.0f;
				return;
			}

			awakeningFlash_ = (std::max)(0.0f, awakeningFlash_ - dt);
			wchar_t text[64]; // 解放の操作や残り時間の表示を組み立てる一時バッファ。
			const bool active = weapon.IsAwakened(); // 解放の残り時間を表示する状態か。
			const bool ready = weapon.IsAwakeningReady(); // 解放の入力案内を表示する状態か。
			const Vector4 barColor = active ? vAwakeningActiveColor_ : (ready ? vAwakeningReadyColor_ : vAwakeningBarColor_); // ゲージの状態に合わせた色。
			if (active)
				swprintf_s(text, L"解放中  %.1f秒", weapon.GetAwakeningRemaining());
			else if (ready)
			{
				const bool pad = nsInput::InputGuideText::GetActiveDevice() == nsInput::EnActiveInputDevice::Gamepad; // ゲームパッドの操作案内を表示するか。
				swprintf_s(text, L"解放可能  %ls", pad ? L"LT + RB" : L"X");
			}
			else
				swprintf_s(text, L"解放  %.0f%%", floorf(weapon.GetAwakeningGauge() * 100.0f + 0.0001f));

			stAwakeningText_.SetText(text);
			stAwakeningText_.SetColor(ready ? vAwakeningReadyColor_ : vWhiteColor_);
			stAwakeningBarFill_.SetMulColor(barColor);
			SetBarRate(stAwakeningBarFill_, active ? weapon.GetAwakeningTimeRatio() : weapon.GetAwakeningGauge());
			const float alpha = active ? 0.11f + 0.26f * (awakeningFlash_ / AWAKENING_FLASH_DURATION) : 0.0f; // 解放中の画面効果と発動直後の明滅を合わせた濃さ。
			stAwakeningOverlay_.SetMulColor({ 0.38f, 0.12f, 0.62f, alpha });
			stAwakeningOverlay_.Update();
		}


		void InGameHud::UpdateMiasmaSound(bool bDraining)
		{
			if (bDraining && pMiasmaSound_ == nullptr)
			{
				pMiasmaSound_ = NewGO<SoundSource>(0);
				pMiasmaSound_->Init(enSoundKind_ValpurgisHeartbeat);
				pMiasmaSound_->Play(true);
			}
			if (pMiasmaSound_ != nullptr && pMiasmaSound_->IsPlaying())
				pMiasmaSound_->SetVolume(bDraining ? g_soundEngine->GetSeVolume() * 0.22f : 0.0f);
		}


		void InGameHud::UpdateSlideEffects(nsActor::Player& player, float dt)
		{
			for (SlideTrail& trail : slideTrails_)
				trail.life = (std::max)(0.0f, trail.life - dt);

			slideTrailSample_ = (std::max)(0.0f, slideTrailSample_ - dt);
			if (dt <= 0.0f || slideTrailSample_ > 0.0f || !player.GetValpurgis().SlidThisFrame())
				return;

			slideTrails_[nextSlideTrail_] = { player.GetPosition(), SLIDE_TRAIL_LIFETIME };
			nextSlideTrail_ = (nextSlideTrail_ + 1) % TRAIL_COUNT;
			slideTrailSample_ = SLIDE_TRAIL_PERIOD;
		}


		void InGameHud::DrawAfterimages(RenderContext& rc)
		{
			for (int i = 0; i < TRAIL_COUNT; ++i)
			{
				const SlideTrail& trail = slideTrails_[i]; // 画面に描く残像の軌跡データ。
				if (trail.life <= 0.0f)
					continue;

				const float fade = trail.life / SLIDE_TRAIL_LIFETIME; // 残像の濃さを減らすための残り表示割合。
				const float angle = static_cast<float>(i) * 2.399963f; // 各速度線が画面上で広がる角度。
				const float radius = 0.76f + (1.0f - fade) * 0.43f; // 速度線を画面中央から外に広げる距離係数。
				const Vector3 position(cosf(angle) * 890.0f * radius, sinf(angle) * 490.0f * radius, 0.0f); // 速度線の画面座標。
				Quaternion rotation; // 速度線を画面中央から外へ向ける回転。
				rotation.SetRotation(Vector3::AxisZ, atan2f(position.y, position.x));
				SpriteRender& line = speedLines_[i];
				line.SetPosition(position);
				line.SetRotation(rotation);
				line.SetScale({ 0.65f + fade * 0.55f, 1.0f, 1.0f });
				line.SetMulColor({ 0.77f, 0.53f, 1.0f, fade * 0.37f });
				line.Update();
				line.Draw(rc);

				const Vector3 center = trail.position + Vector3(0.0f, 63.0f, 0.0f); // 残像の足元から胴体の中心へ補正した位置。
				const float depth = (center - g_camera3D->GetPosition()).Dot(g_camera3D->GetForward()); // カメラの前方軸に沿った残像までの距離。
				if (depth < 180.0f)
					continue;

				Vector2 projected; // 残像のワールド位置を投影した画面座標。
				g_camera3D->CalcScreenPositionFromWorldPosition(projected, center);
				const float scale = 630.0f / depth; // カメラからの距離を反映した残像のサイズ係数。
				SpriteRender& afterimage = afterimages_[i];
				afterimage.SetPosition({ projected.x, projected.y, 0.0f });
				afterimage.SetScale({ scale, scale, 1.0f });
				afterimage.SetMulColor({ 0.62f, 0.31f, 0.92f, fade * 0.22f });
				afterimage.Update();
				afterimage.Draw(rc);
			}
		}


		void InGameHud::OnGameEvent(const nsEvent::GameEvent& stEvent)
		{
			if (stEvent.enType_ == nsEvent::EnGameEvent::PlayerJustDodged)
			{
				SoundManager::Get().PlaySE(enSoundKind_Notify);
				return;
			}

			if (stEvent.enType_ == nsEvent::EnGameEvent::WeaponDualWielded)
			{
				SoundManager::Get().PlaySE(enSoundKind_Notify);
				return;
			}
			if (stEvent.enType_ == nsEvent::EnGameEvent::ValpurgisAwakeningReady)
			{
				SoundManager::Get().PlaySE(enSoundKind_ValpurgisAwakeningReady);
				return;
			}
			if (stEvent.enType_ == nsEvent::EnGameEvent::ValpurgisAwakeningStarted)
			{
				awakeningFlash_ = AWAKENING_FLASH_DURATION;
				SoundManager::Get().PlaySE(enSoundKind_ValpurgisAwakeningStart);
				return;
			}
			if (stEvent.enType_ == nsEvent::EnGameEvent::ValpurgisSlideStarted)
			{
				SoundManager::Get().PlaySE(enSoundKind_ValpurgisWhoosh);
				return;
			}
			const bool bValpurgisKill = stEvent.enType_ == nsEvent::EnGameEvent::ValpurgisKilled; // 通常時の撃破通知か。
			if (bValpurgisKill || stEvent.enType_ == nsEvent::EnGameEvent::ValpurgisAwakenedKill)
			{
				/* 貫通で同時に倒した敵の数だけ金属音が重ならないようにする。*/
				if (fValpurgisKillSoundCooldown_ <= 0.0f)
				{
					SoundManager::Get().PlaySE(enSoundKind_ValpurgisKill);
					fValpurgisKillSoundCooldown_ = 0.075f;
				}
				return;
			}

			/* 攻撃を受けたら画面を赤く光らせる。*/
			if (stEvent.enType_ == nsEvent::EnGameEvent::PlayerDamaged)
			{
				fDamageFlashTimer_ = fDamageFlashTime_;
				return;
			}

			/* 命中以外の通知では何もしない。*/
			if (stEvent.enType_ != nsEvent::EnGameEvent::BulletHit)
				return;

			/* 印を出し、弱点かどうかを覚えておく。*/
			bLastHitCritical_ = stEvent.bIsCritical_;

			/* 弱点は気づけるよう長めに残す。*/
			fHitMarkerTimer_ = bLastHitCritical_ ? fCriticalMarkerLifeTime_ : fHitMarkerLifeTime_;

			/* ダメージ量が乗っていれば数値も出す(表示しない方針のときは何もしない)。*/
			if (!bShowDamageNumber_ || stEvent.iParam_ <= 0)
				return;

			fDamageTimer_ = fDamageLifeTime_;
			swprintf_s(wcDamage_, L"%d", stEvent.iParam_);
			stDamageText_.SetText(wcDamage_);

			/* 弱点なら数値の色も変える。*/
			if (stEvent.bIsCritical_)
				stDamageText_.SetColor(vCriticalDamageColor_);
			else
				stDamageText_.SetColor(vWhiteColor_);
		}


		void InGameHud::Render(RenderContext& rc)
		{
			if (nsSystem::IsCinematicActive())
				return;

			/* 幕を最初に描いて、他のUIはその上に重ねる。*/
			stDamageOverlay_.Draw(rc);
			stGrayOverlay_.Draw(rc);
			if (showAwakeningHud_)
				stAwakeningOverlay_.Draw(rc);
			if (!nsSystem::IsGamePaused())
				DrawAfterimages(rc);
			if (relicHoldRatio_ > 0.0f)
			{
				relicHoldBack_.Draw(rc);
				relicHoldFill_.Draw(rc);
			}

			/* 体力バー(下地→恒久→一時)。*/
			//stHealthBarBack_.Draw(rc);
			//stHealthBarMain_.Draw(rc);
			//stHealthBarTemp_.Draw(rc);

			/* メディキットの進行バー。*/
			stHealBarBack_.Draw(rc);
			stHealBarFill_.Draw(rc);

			/* クロスヘアと各種テキストを描画する。*/
			for (int i = 0; i < 4; i++)
				aCrosshair_[i].Draw(rc);
			//stHpText_.Draw(rc);
			stBuffText_.Draw(rc);
			//stAmmoText_.Draw(rc);
			stObjective_.Draw(rc);
			stValpurgisText_.Draw(rc);
			if (showAwakeningHud_)
			{
				stAwakeningBarBack_.Draw(rc);
				stAwakeningBarFill_.Draw(rc);
				stAwakeningText_.Draw(rc);
			}
			stItemText_.Draw(rc);
			stStatusText_.Draw(rc);
			stHealText_.Draw(rc);
			stPauseText_.Draw(rc);
			stHitMarker_.Draw(rc);
			stDamageText_.Draw(rc);

			/* 二丁持ちになった瞬間の闇は、画面全体(UI も)を包むので最後に描く。*/
			stDualFlashOverlay_.Draw(rc);
		}
	}
}
