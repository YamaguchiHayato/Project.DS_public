#include "stdafx.h"
#include "ScreenShatterUI.h"
#include "Src/Sound/SoundManager.h"
#include "Src/Sound/Types.h"
#include <cmath>

namespace
{
	/*--------------------------------------------------------------------------*/
	/* アセット・画面                                                           */
	/*--------------------------------------------------------------------------*/
	const char* PATH_WHITE = "Assets/sprite/white.dds";					//! 単色スプライト。破片・暗転もこれだけ使い、新規画像は増やさない。
	const char* PATH_FX = "Assets/shader/Title/ScreenShatter.fx";		//! ヒビ伸長と白フラッシュを描く専用シェーダー。
	const char* PATH_SPRITE_FX = "Assets/shader/sprite.fx";				//! 暗転幕と破片用の通常スプライトシェーダー。
	const int DDS_SLOT_PRIMARY = 0;										//! SpriteInitData::m_ddsFilePath のメインスロット番号。
	const float SCREEN_W = 1920.0f;										//! UI座標系の基準幅（中央原点）。
	const float SCREEN_H = 1080.0f;										//! UI座標系の基準高さ（上が+Y）。
	const float LAYER_PAD_PX = 40.0f;									//! 画面揺れで端が切れないよう、フルスクリーン層を少し大きくする余白。
	const float UV_CENTER = 0.5f;										//! 中央原点座標を 0〜1 のUV空間へ移すための中心オフセット。

	/*--------------------------------------------------------------------------*/
	/* タイムライン（全体 約 0.90 秒）                                           */
	/*--------------------------------------------------------------------------*/
	const float TOTAL_SEC = 0.90f;										//! 着弾から暗転完了までの総時間。MenuSceneの待ちと揃える。
	const float FLASH_SEC = 0.07f;										//! 着弾直後の白フラッシュが消えるまでの時間。
	const float CRACK_GROW_SEC = 0.08f;									//! ヒビが最大長まで伸びきるまでの時間。
	const float HOLD_SEC = 0.16f;										//! ヒビだけ見せて破片を溜めるタメ時間。ここを過ぎると飛散開始。
	const float FADE_START_SEC = 0.52f;									//! 黒幕のフェードアウト開始時刻。
	const float SHAKE_SEC = 0.16f;										//! 着弾直後の画面揺れが収まるまでの時間。
	const float MAX_DELTA = 0.05f;										//! スパイクフレームで演出が一気に飛ぶのを防ぐdt上限。
	const float CRACK_FADE_SEC = 0.40f;									//! タメ終了後、ヒビ線を薄くして消す所要時間。

	/*--------------------------------------------------------------------------*/
	/* 画面揺れ                                                                 */
	/*--------------------------------------------------------------------------*/
	const float SHAKE_AMP_PX = 18.0f;									//! 揺れの初期振幅（px）。大きいほど衝撃が強い。
	const float SHAKE_FREQ_X = 140.0f;									//! 横揺れの速さ係数。
	const float SHAKE_FREQ_Y = 115.0f;									//! 縦揺れの速さ係数（横とずらして規則感を減らす）。
	const float SHAKE_Y_SCALE = 0.7f;									//! 縦揺れを横より弱めて見やすくする倍率。

	/*--------------------------------------------------------------------------*/
	/* ガラス破片の見た目・物理                                                 */
	/*--------------------------------------------------------------------------*/
	const float SHARD_GRAVITY = 2400.0f;								//! 飛散後の落下加速度（px/秒^2）。
	const float SHARD_SPEED_MIN = 850.0f;								//! 放射初速の下限。近距離破片用。
	const float SHARD_SPEED_MAX = 1750.0f;								//! 放射初速の上限。遠くまで飛ぶ破片用。
	const Vector3 GLASS_TINT = { 0.84f, 0.95f, 1.0f };					//! ガラスの青白い反射色（RGB）。アルファは別管理。
	const Vector4 COLOR_OPAQUE_WHITE = { 1.0f, 1.0f, 1.0f, 1.0f };		//! ヒビ層を不透明白で出すときの乗算色。
	const Vector4 COLOR_CLEAR_WHITE = { 1.0f, 1.0f, 1.0f, 0.0f };		//! 初期非表示用（白・透明）。
	const Vector4 COLOR_CLEAR_BLACK = { 0.0f, 0.0f, 0.0f, 0.0f };		//! 暗転幕の初期状態（黒・透明）。
	const int SHARD_NEEDLE_MOD = 3;										//! i%これ!=0を細長い針状にし、残りを粒にして混在させる。
	const float NEEDLE_W_MIN = 3.0f;									//! 針状破片の幅下限。
	const float NEEDLE_W_RANGE = 7.0f;									//! 針状破片の幅の乱数幅。
	const float NEEDLE_H_MIN = 28.0f;									//! 針状破片の長さ下限。
	const float NEEDLE_H_RANGE = 65.0f;									//! 針状破片の長さの乱数幅。
	const float GRAIN_W_MIN = 6.0f;										//! 粒破片の幅下限。
	const float GRAIN_W_RANGE = 10.0f;									//! 粒破片の幅の乱数幅。
	const float GRAIN_H_MIN = 8.0f;										//! 粒破片の高さ下限。
	const float GRAIN_H_RANGE = 14.0f;									//! 粒破片の高さの乱数幅。
	const float SHARD_ALPHA_MIN = 0.42f;								//! 破片の基準不透明度の下限（半透明ガラス）。
	const float SHARD_ALPHA_RANGE = 0.48f;								//! 基準不透明度の乱数幅。
	const float TWO_PI = 6.2831853f;									//! 2π。向き・回転の乱数に使う。
	const float SHARD_SPAWN_RAD_MIN = 25.0f;							//! 着弾点から破片を置く最小距離（ヒビの内側すぎを避ける）。
	const float SHARD_SPAWN_RAD_RANGE = 340.0f;							//! 初期配置半径の乱数幅。ヒビの広がりに合わせる。
	const float SHARD_UP_BOOST = 220.0f;								//! 発射時に少し上方向へ乗せる速度。落ち感を作る。
	const float SHARD_SPIN_MAX = 16.0f;									//! 破片の最大角速度（ラジアン/秒相当）。
	const float SHARD_SPIN_RAND_SPAN = 2.0f;							//! Frand結果を0〜2に広げ、続けてBIASを引いて-1〜1にする。
	const float SHARD_SPIN_RAND_BIAS = 1.0f;							//! 回転向きを左右両方可にするための減算値。
	const float SHARD_DIR_EPS = 0.001f;									//! 着弾点と重なって方向がゼロになるのを防ぐ閾値。
	const float SHARD_OUT_MARGIN = 0.65f;								//! 画面幅/高さのこの比率を超えたら画面外とみなしフェード開始。
	const float SHARD_FADE_SPEED = 4.0f;								//! 画面外破片のアルファ減少速度（/秒）。
	const float SHARD_GLINT_BASE = 0.7f;								//! 回転明滅の最低倍率。完全に暗くしない。
	const float SHARD_GLINT_AMP = 0.3f;									//! 回転明滅の振幅。キラッと見せる。
	const float SHARD_GLINT_ROT_MUL = 2.0f;								//! 回転角に掛ける明滅周波数。
	const float SHARD_DRAW_ALPHA_MIN = 0.01f;							//! これ未満のアルファは描画スキップしてコストを削る。
	const float FLASH_FULL = 1.0f;										//! フラッシュ最大強度。
	const float CRACK_ALPHA_FULL = 1.0f;								//! ヒビ不透明度の初期値。
	const float ALPHA_ZERO = 0.0f;										//! 完全透明時のアルファ値。

	/*--------------------------------------------------------------------------*/
	/* Frand用seed（破片インデックスiに掛けて、用途ごとに別系列の乱数にする） */
	/* 同じ式なら毎回同じ破片配置・初速になる（決定的）。                      */
	/*--------------------------------------------------------------------------*/
	const int FRAND_MUL_SIZE_W = 3;										//! Init: 幅乱数の乗数。
	const int FRAND_ADD_SIZE_W = 1;										//! Init: 幅乱数の加算。
	const int FRAND_MUL_SIZE_H = 5;										//! Init: 高さ乱数の乗数。
	const int FRAND_ADD_SIZE_H = 2;										//! Init: 高さ乱数の加算。
	const int FRAND_MUL_ROT = 7;										//! Init: 初期回転角の乗数。
	const int FRAND_ADD_ROT = 3;										//! Init: 初期回転角の加算。
	const int FRAND_MUL_BASE_ALPHA = 9;									//! Init: 基準アルファの乗数。
	const int FRAND_ADD_BASE_ALPHA = 6;									//! Init: 基準アルファの加算。
	const int FRAND_MUL_SPAWN_ANG = 11;									//! Reset: 初期配置角度の乗数。
	const int FRAND_ADD_SPAWN_ANG = 4;									//! Reset: 初期配置角度の加算。
	const int FRAND_MUL_SPAWN_RAD = 13;									//! Reset: 初期配置半径の乗数。
	const int FRAND_ADD_SPAWN_RAD = 5;									//! Reset: 初期配置半径の加算。
	const int FRAND_MUL_FALLBACK_ANG = 17;								//! 飛散: 方向がゼロのときの代替角度の乗数。
	const int FRAND_ADD_FALLBACK_ANG = 8;								//! 飛散: 代替角度の加算。
	const int FRAND_MUL_SPEED = 19;										//! 飛散: 初速乱数の乗数。
	const int FRAND_ADD_SPEED = 9;										//! 飛散: 初速乱数の加算。
	const int FRAND_MUL_SPIN = 23;										//! 飛散: 回転速度乱数の乗数。
	const int FRAND_ADD_SPIN = 10;										//! 飛散: 回転速度乱数の加算。

	/*--------------------------------------------------------------------------*/
	/* LCG（決定的な乱数。同じseedなら毎回同じ破片配置になる）                 */
	/*--------------------------------------------------------------------------*/
	const int LCG_MUL = 1103515245;										//! 線形合同法の乗数（glibc系）。
	const int LCG_ADD = 12345;											//! 線形合同法の加算。
	const int LCG_MASK = 0x7fffffff;									//! 符号ビットを落として0〜INT_MAXに収めるマスク。

	/**
	 * @brief  入力値を 0.0f〜1.0f の範囲に収める。
	 * @param  v 入力値。
	 * @return クランプ後の値。
	 */
	float Clamp01(float v)
	{
		return (std::max)(0.0f, (std::min)(1.0f, v));
	}

	/**
	 * @brief  決定的な疑似乱数（0.0f〜1.0f）を返す。同じ seed なら毎回同じ値を返す。
	 * @param  seed 乱数の種。
	 * @return 0.0f〜1.0f の乱数値。
	 */
	float Frand(int seed)
	{
		seed = (seed * LCG_MUL + LCG_ADD) & LCG_MASK;
		return static_cast<float>(seed) / static_cast<float>(LCG_MASK);
	}

	/**
	 * @brief  Z軸周りの回転クォータニオンを生成する。
	 * @param  rad 回転角（ラジアン）。
	 * @return 生成したクォータニオン。
	 */
	Quaternion MakeRotZ(float rad)
	{
		Quaternion q;
		q.SetRotation(Vector3::AxisZ, rad);
		return q;
	}

	/**
	 * @brief  破片インデックスと用途別の係数から Frand 用の種を作る。
	 * @param  index 破片の配列インデックス。
	 * @param  mul   用途別の乗数。
	 * @param  add   用途別の加算値。
	 * @return 算出した乱数種。
	 */
	int MakeFrandSeed(int index, int mul, int add)
	{
		return index * mul + add;
	}
}


namespace nsApp
{
	namespace nsUI
	{
		void ScreenShatterUI::InitFullscreenSprite(Sprite& sprite, const char* fxPath, void* cb, UINT cbSize, const Vector4& initialColor)
		{
			/* 画面揺れで端が見切れないよう余白を足したサイズで初期化する。*/
			SpriteInitData data;
			data.m_ddsFilePath[DDS_SLOT_PRIMARY] = PATH_WHITE;
			data.m_width = static_cast<UINT>(SCREEN_W + LAYER_PAD_PX);
			data.m_height = static_cast<UINT>(SCREEN_H + LAYER_PAD_PX);
			data.m_fxFilePath = fxPath;
			data.m_expandConstantBuffer = cb;
			data.m_expandConstantBufferSize = cbSize;
			data.m_alphaBlendMode = AlphaBlendMode_Trans;

			sprite.Init(data);
			sprite.SetMulColor(initialColor);
			sprite.Update(Vector3::Zero, Quaternion::Identity, Vector3::One, centerPivot_);
		}


		void ScreenShatterUI::InitShard(Shard& shard, int index)
		{
			/* 針状と粒状の2種類を混ぜてガラス破片らしい形状差を作る。*/
			const bool isNeedle = (index % SHARD_NEEDLE_MOD) != 0;
			const float randW = Frand(MakeFrandSeed(index, FRAND_MUL_SIZE_W, FRAND_ADD_SIZE_W));
			const float randH = Frand(MakeFrandSeed(index, FRAND_MUL_SIZE_H, FRAND_ADD_SIZE_H));
			const float w = isNeedle ? (NEEDLE_W_MIN + randW * NEEDLE_W_RANGE) : (GRAIN_W_MIN + randW * GRAIN_W_RANGE);
			const float h = isNeedle ? (NEEDLE_H_MIN + randH * NEEDLE_H_RANGE) : (GRAIN_H_MIN + randH * GRAIN_H_RANGE);

			shard.rot = Frand(MakeFrandSeed(index, FRAND_MUL_ROT, FRAND_ADD_ROT)) * TWO_PI;
			shard.baseAlpha = SHARD_ALPHA_MIN + Frand(MakeFrandSeed(index, FRAND_MUL_BASE_ALPHA, FRAND_ADD_BASE_ALPHA)) * SHARD_ALPHA_RANGE;
			shard.alpha = ALPHA_ZERO;

			SpriteInitData data;
			data.m_ddsFilePath[DDS_SLOT_PRIMARY] = PATH_WHITE;
			data.m_width = static_cast<UINT>(w);
			data.m_height = static_cast<UINT>(h);
			data.m_fxFilePath = PATH_SPRITE_FX;
			data.m_alphaBlendMode = AlphaBlendMode_Trans;

			shard.sprite.Init(data);
			shard.sprite.SetMulColor({ GLASS_TINT.x, GLASS_TINT.y, GLASS_TINT.z, ALPHA_ZERO });
			shard.sprite.Update(Vector3::Zero, MakeRotZ(shard.rot), Vector3::One, centerPivot_);
		}


		void ScreenShatterUI::ResetShard(Shard& shard, int index)
		{
			/* 着弾点の周囲に放射配置し、タメが終わるまでは透明にして待機させる。*/
			const float ang = Frand(MakeFrandSeed(index, FRAND_MUL_SPAWN_ANG, FRAND_ADD_SPAWN_ANG)) * TWO_PI;
			const float rad = SHARD_SPAWN_RAD_MIN + Frand(MakeFrandSeed(index, FRAND_MUL_SPAWN_RAD, FRAND_ADD_SPAWN_RAD)) * SHARD_SPAWN_RAD_RANGE;

			shard.pos.x = impactPos_.x + std::cosf(ang) * rad;
			shard.pos.y = impactPos_.y + std::sinf(ang) * rad;
			shard.vel = Vector2::Zero;
			shard.rotSpeed = 0.0f;
			shard.alpha = ALPHA_ZERO;

			shard.sprite.SetMulColor({ GLASS_TINT.x, GLASS_TINT.y, GLASS_TINT.z, ALPHA_ZERO });
			shard.sprite.Update({ shard.pos.x, shard.pos.y, 0.0f }, MakeRotZ(shard.rot), Vector3::One, centerPivot_);
		}


		void ScreenShatterUI::LaunchShard(Shard& shard, int index)
		{
			/* 着弾点から破片位置への外向き単位ベクトルを求める。*/
			Vector2 dir(shard.pos.x - impactPos_.x, shard.pos.y - impactPos_.y);
			const float len = std::sqrtf(dir.x * dir.x + dir.y * dir.y);
			if (len > SHARD_DIR_EPS)
			{
				dir.x /= len;
				dir.y /= len;
			}
			else
			{
				/* 着弾点と重なる破片は、代替角度でランダム方向を決める。*/
				const float ang = Frand(MakeFrandSeed(index, FRAND_MUL_FALLBACK_ANG, FRAND_ADD_FALLBACK_ANG)) * TWO_PI;
				dir.x = std::cosf(ang);
				dir.y = std::sinf(ang);
			}

			/* 初速は最小〜最大の間で破片ごとにばらつかせる。*/
			const float speed = SHARD_SPEED_MIN + Frand(MakeFrandSeed(index, FRAND_MUL_SPEED, FRAND_ADD_SPEED)) * (SHARD_SPEED_MAX - SHARD_SPEED_MIN);
			shard.vel.x = dir.x * speed;
			shard.vel.y = dir.y * speed + SHARD_UP_BOOST;

			/* 回転速度は-1〜1に正規化した乱数へ最大角速度を掛ける。*/
			const float spin01 = Frand(MakeFrandSeed(index, FRAND_MUL_SPIN, FRAND_ADD_SPIN));
			shard.rotSpeed = (spin01 * SHARD_SPIN_RAND_SPAN - SHARD_SPIN_RAND_BIAS) * SHARD_SPIN_MAX;
			shard.alpha = shard.baseAlpha;
		}


		void ScreenShatterUI::UpdateShard(Shard& shard, float dt)
		{
			/* 重力による落下と回転を進める。*/
			shard.vel.y -= SHARD_GRAVITY * dt;
			shard.pos.x += shard.vel.x * dt;
			shard.pos.y += shard.vel.y * dt;
			shard.rot += shard.rotSpeed * dt;

			/* 回転に応じて反射が明滅するように見せる。*/
			const float glint = SHARD_GLINT_BASE + SHARD_GLINT_AMP * std::fabsf(std::sinf(shard.rot * SHARD_GLINT_ROT_MUL));
			const bool out = shard.pos.x < -SCREEN_W * SHARD_OUT_MARGIN || shard.pos.x > SCREEN_W * SHARD_OUT_MARGIN || shard.pos.y < -SCREEN_H * SHARD_OUT_MARGIN || shard.pos.y > SCREEN_H * SHARD_OUT_MARGIN;

			/* 画面外に出た破片は徐々に透明化して消す。*/
			if (out)
				shard.alpha = (std::max)(ALPHA_ZERO, shard.alpha - dt * SHARD_FADE_SPEED);

			shard.sprite.SetMulColor({ GLASS_TINT.x, GLASS_TINT.y, GLASS_TINT.z, shard.alpha * glint });
			shard.sprite.Update({ shard.pos.x, shard.pos.y, 0.0f }, MakeRotZ(shard.rot), Vector3::One, centerPivot_);
		}


		void ScreenShatterUI::Init()
		{
			/* ヒビと白フラッシュは専用fx、暗転幕は通常スプライトfxで初期化する。*/
			InitFullscreenSprite(crackLayer_, PATH_FX, &cb_, sizeof(ShatterCB), COLOR_CLEAR_WHITE);
			InitFullscreenSprite(fade_, PATH_SPRITE_FX, nullptr, 0, COLOR_CLEAR_BLACK);

			/* 針状と粒を混ぜたガラス片を事前生成する。位置はPlay時に着弾点へ合わせる。*/
			for (int i = 0; i < kShardCount; ++i)
				InitShard(shards_[i], i);

			inited_ = true;
			playing_ = false;
			finished_ = false;
		}


		Vector2 ScreenShatterUI::ToUV(const Vector2& screenPos) const
		{
			/* 中央原点・上が+Yの画面座標を、シェーダー用の左上原点UVへ変換する。*/
			return Vector2(screenPos.x / SCREEN_W + UV_CENTER, UV_CENTER - screenPos.y / SCREEN_H);
		}


		Vector2 ScreenShatterUI::CalcShakeOffset(float t) const
		{
			/* 着弾直後の画面揺れ。時間経過で減衰する。*/
			if (t >= SHAKE_SEC)
				return Vector2::Zero;

			/* 揺れの減衰は二次関数的にする。*/
			const float decay = FLASH_FULL - (t / SHAKE_SEC);
			const float amp = SHAKE_AMP_PX * decay * decay;
			return Vector2(std::sinf(t * SHAKE_FREQ_X) * amp, std::cosf(t * SHAKE_FREQ_Y) * amp * SHAKE_Y_SCALE);
		}


		void ScreenShatterUI::ResetShards()
		{
			/* タメのあいだ破片を隠し、ヒビ領域の座標にスタンバイする。*/
			for (int i = 0; i < kShardCount; ++i)
				ResetShard(shards_[i], i);

			shardsReleased_ = false;
		}


		void ScreenShatterUI::Play(const Vector2& impactPos)
		{
			/* すでに演出中なら無視する。*/
			if (!inited_ || playing_)
				return;

			/* 着弾点を記録し、演出開始。*/
			impactPos_ = impactPos;
			elapsed_ = 0.0f;
			playing_ = true;
			finished_ = false;
			shakeOffset_ = Vector2::Zero;
			ResetShards();

			/* 既存のハンドガンSEを流用する。新規SEアセットは追加しない。*/
			SoundManager::Get().PlaySE(enSoundKind_HandGun_Fire, false, false);
		}


		void ScreenShatterUI::UpdateShards(float dt)
		{
			/* 飛散後の破片は重力で落下し、回転しながら画面外へ消えていく。*/
			for (int i = 0; i < kShardCount; ++i)
				UpdateShard(shards_[i], dt);
		}


		void ScreenShatterUI::UpdateFade(float t)
		{
			/* 黒暗転幕は、着弾から一定時間後に徐々に濃くしていく。*/
			float a = ALPHA_ZERO;
			if (t >= FADE_START_SEC)
				a = Clamp01((t - FADE_START_SEC) / (TOTAL_SEC - FADE_START_SEC));

			/* 透明度をシェーダーへ渡す。*/
			fade_.SetMulColor({ 0.0f, 0.0f, 0.0f, a });
			fade_.Update(Vector3::Zero, Quaternion::Identity, Vector3::One, centerPivot_);
		}


		void ScreenShatterUI::Update(float deltaTime)
		{
			/* 再生中でなければ何もしない。*/
			if (!playing_)
				return;

			/* スパイクフレームで演出が一気に飛ぶのを防ぐため、dt上限を設ける。*/
			const float dt = (std::min)(deltaTime, MAX_DELTA);
			elapsed_ += dt;
			const float t = elapsed_;

			shakeOffset_ = CalcShakeOffset(t);

			/* 着弾直後だけ白フラッシュを強く出し、すぐ減衰させる。*/
			float flash = ALPHA_ZERO;
			if (t < FLASH_SEC)
				flash = FLASH_FULL - (t / FLASH_SEC);

			/* ヒビを先に伸ばし、タメ後は薄くして破片へ主役を渡す。*/
			const float crackLen = Clamp01(t / CRACK_GROW_SEC);
			float crackAlpha = CRACK_ALPHA_FULL;
			if (t > HOLD_SEC)
				crackAlpha = Clamp01(CRACK_ALPHA_FULL - (t - HOLD_SEC) / CRACK_FADE_SEC);

			/* シェーダーへ着弾UV・経過・ヒビ長・フラッシュ・ヒビ濃さを渡す。*/
			cb_.impactUV = ToUV(Vector2(impactPos_.x + shakeOffset_.x, impactPos_.y + shakeOffset_.y));
			cb_.timeSec = t;
			cb_.crackLen = crackLen;
			cb_.flash = flash;
			cb_.crackAlpha = crackAlpha;

			/* ヒビ層は白フラッシュと同じく、揺れに合わせて描画位置をずらす。*/
			crackLayer_.SetMulColor(COLOR_OPAQUE_WHITE);
			crackLayer_.Update({ shakeOffset_.x, shakeOffset_.y, 0.0f }, Quaternion::Identity, Vector3::One, centerPivot_);

			/* タメ終了の1回だけ、着弾点から外側へ初速を与えて飛散させる。*/
			if (t >= HOLD_SEC && !shardsReleased_)
			{
				shardsReleased_ = true;
				for (int i = 0; i < kShardCount; ++i)
					LaunchShard(shards_[i], i);
			}

			/* タメ終了後は破片を飛ばす。*/
			if (shardsReleased_)
				UpdateShards(dt);

			UpdateFade(t);

			/* 総時間を超えたら再生終了。MenuScene側がIsFinishedを見てLoadingへ進む。*/
			if (t >= TOTAL_SEC)
			{
				playing_ = false;
				finished_ = true;
			}
		}


		void ScreenShatterUI::Draw(RenderContext& rc)
		{
			/* 再生中でなければ描画しない。*/
			if (!playing_ && !finished_)
				return;

			/* 2D描画用のレンダーキューに登録する。*/
			g_renderingEngine->AddRenderObject(this);
		}


		void ScreenShatterUI::OnRender2D(RenderContext& rc)
		{
			if (!playing_ && !finished_)
				return;

			/* 奥: ヒビ／フラッシュ → ガラス破片 → 最前面: 黒暗転幕。*/
			crackLayer_.Draw(rc);

			for (int i = 0; i < kShardCount; ++i)
			{
				if (shards_[i].alpha > SHARD_DRAW_ALPHA_MIN)
					shards_[i].sprite.Draw(rc);
			}

			fade_.Draw(rc);
		}
	}
}