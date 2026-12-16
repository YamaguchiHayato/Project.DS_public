#include "stdafx.h"
#include "DifficultyVisualBank.h"
#include <algorithm>
#include <array>

namespace
{
	using namespace nsApp::nsUI;
	using namespace nsApp::nsData;

	/*--------------------------------------------------------------------------*/
	/* 共有テクスチャリソースパス                                               */
	/*--------------------------------------------------------------------------*/
	const char* SHARED_PATH_WHITE = "Assets/sprite/white.dds";					//!< 単色矩形描画用の白テクスチャ。
	const char* SHARED_PATH_CYLINDER = "Assets/image/Difficulty/cylinder.DDS";	//!< 6穴シリンダー本体テクスチャ。
	const char* SHARED_PATH_SKULL = "Assets/image/Difficulty/scull.DDS";			//!< 通常スカルテクスチャ。
	const char* SHARED_PATH_MAD_SKULL = "Assets/image/Difficulty/scull_soul.DDS";	//!< ヒビ割れスカルテクスチャ。
	const char* SHARED_PATH_SOUL = "Assets/image/Difficulty/soul.DDS";				//!< 立ち上る魂・奥の炎テクスチャ。

	/*--------------------------------------------------------------------------*/
	/* Hard 専用パーツテクスチャリソースパス                                    */
	/*--------------------------------------------------------------------------*/
	const char* HARD_PATH_SKULL_BASE = "Assets/image/Difficulty/hard_skull_base.dds";			//!< Hard 破裂前の通常ドクロ。
	const char* HARD_PATH_CRACK_GLOW = "Assets/image/Difficulty/hard_crack_glow.dds";			//!< Hard ヒビの発光。
	const char* HARD_PATH_SKULL_BOTTOM = "Assets/image/Difficulty/hard_skull_bottom.dds";		//!< Hard 破裂後の下半分ドクロ。
	const char* HARD_PATH_SKULL_TOP = "Assets/image/Difficulty/hard_skull_top.dds";				//!< Hard 吹き飛ぶ頭頂パーツ。
	const char* HARD_PATH_BURST_FLASH = "Assets/image/Difficulty/hard_burst_flash.dds";			//!< Hard 破裂瞬間の閃光。
	const char* HARD_PATH_SKULL_SHARDS = "Assets/image/Difficulty/hard_skull_shards.dds";		//!< Hard 飛び散る破片。
	const char* HARD_PATH_SOUL_MAIN = "Assets/image/Difficulty/hard_soul_main.dds";				//!< Hard 立ち上る白い魂本体。
	const char* HARD_PATH_SOUL_TRAIL = "Assets/image/Difficulty/hard_soul_trail.dds";			//!< Hard 魂の炎軌跡。
	const char* HARD_PATH_SOUL_PARTICLES = "Assets/image/Difficulty/hard_soul_particles.dds";	//!< Hard 舞い上がる火の粉粒子。

	/*--------------------------------------------------------------------------*/
	/* Lunatic 専用パーツテクスチャリソースパス                                 */
	/*--------------------------------------------------------------------------*/
	const char* LUNATIC_PATH_CYLINDER = "Assets/image/Difficulty/cylinder_lunastic.dds";		//!< Lunatic 茨付き6連シリンダー。
	const char* LUNATIC_PATH_SKULL_BASE = "Assets/image/Difficulty/lunatic_skull_base.dds";		//!< Lunatic 骸骨本体。
	const char* LUNATIC_PATH_SKULL_THORNS = "Assets/image/Difficulty/lunatic_skull_thorns.dds";	//!< Lunatic 有刺鉄線。
	const char* LUNATIC_PATH_SCREEN_TEAR = "Assets/image/Difficulty/lunatic_screen_tear.dds";	//!< Lunatic 画面破れ目フレーム。
	const char* LUNATIC_PATH_EYE_CLOSED = "Assets/image/Difficulty/lunatic_eye_closed.dds";		//!< Lunatic 閉じた目。
	const char* LUNATIC_PATH_EYE_PUPIL = "Assets/image/Difficulty/lunatic_eye_pupil.dds";		//!< Lunatic 第三の目瞳孔。
	const char* LUNATIC_PATH_EYE_BASE = "Assets/image/Difficulty/lunatic_eye_base.dds";

	/*--------------------------------------------------------------------------*/
	/* 6穴シリンダー上の対応穴番号                                              */
	/*--------------------------------------------------------------------------*/
	constexpr int DIFFICULTY_COUNT = static_cast<int>(EnDifficulty::enCount);	//!< 難易度の総数（4）。
	constexpr int CHAMBER_TUTORIAL = 5;		//!< Tutorial の穴番号。
	constexpr int CHAMBER_EASY = 0;			//!< Easy の穴番号。
	constexpr int CHAMBER_HARD = 1;			//!< Hard の穴番号。
	constexpr int CHAMBER_LUNATIC = 2;		//!< Lunatic の穴番号。

	/*--------------------------------------------------------------------------*/
	/* 難易度ごとのテーマカラー                                                 */
	/*--------------------------------------------------------------------------*/
	const Vector4 COLOR_TUTORIAL = { 0.30f, 0.95f, 0.50f, 1.0f };	//!< Tutorial（緑）。
	const Vector4 COLOR_EASY = { 0.30f, 0.80f, 1.00f, 1.0f };		//!< Easy（青）。
	const Vector4 COLOR_HARD = { 1.00f, 0.60f, 0.20f, 1.0f };		//!< Hard（橙）。
	const Vector4 COLOR_LUNATIC = { 0.98f, 0.22f, 0.28f, 1.0f };	//!< Lunatic（赤）。

	/*--------------------------------------------------------------------------*/
	/* アニメーション固有パラメータ定数                                         */
	/*--------------------------------------------------------------------------*/
	constexpr float ZERO_SPEED = 0.0f;					//!< 回転・脈動なしのゼロ速度。
	constexpr float TUT_OUTER_ROT_SPEED = 25.0f;		//!< Tutorial 外枠回転速度（度/秒）。
	constexpr float TUT_CORE_PULSE_AMP = 0.10f;			//!< Tutorial コア呼吸振幅。
	constexpr float TUT_CORE_PULSE_SPEED = 2.6f;		//!< Tutorial コア呼吸速度。

	constexpr float EASY_OUTER_ROT_SPEED = 45.0f;		//!< Easy 外枠回転速度（度/秒）。
	constexpr float EASY_FLOAT_AMP = 10.0f;				//!< Easy 上下浮遊振幅（px）。
	constexpr float EASY_FLOAT_SPEED = 2.5f;			//!< Easy 上下浮遊速度。

	constexpr float HARD_OUTER_ROT_SPEED = 110.0f;		//!< Hard 外枠回転速度（度/秒）。
	constexpr float HARD_INNER_ROT_SPEED = -150.0f;		//!< Hard 内枠逆回転速度（度/秒）。

	constexpr float LUNA_OUTER_ROT_SPEED = -240.0f;		//!< Lunatic 外枠高速逆回転速度（度/秒）。
	constexpr float LUNA_INNER_ROT_SPEED = 320.0f;		//!< Lunatic 内枠高速正回転速度（度/秒）。

	/*--------------------------------------------------------------------------*/
	/* 難易度別の初期定義テーブル（EnDifficulty の並び順に一致）                */
	/*--------------------------------------------------------------------------*/
	const std::array<DifficultyVisualData, DIFFICULTY_COUNT> DIFFICULTY_MASTER_TABLE =
	{
		/* Tutorial（緑）*/
		DifficultyVisualData
		(
			EnDifficulty::enTutorial,
			CHAMBER_TUTORIAL,
			L"Tutorial",
			L"操作を確認しながら遊べる。",
			COLOR_TUTORIAL,
			ChamberAnimSpec(TUT_OUTER_ROT_SPEED, ZERO_SPEED, TUT_CORE_PULSE_AMP, TUT_CORE_PULSE_SPEED)
		),

		/* Easy（青）*/
		DifficultyVisualData
		(
			EnDifficulty::enEasy,
			CHAMBER_EASY,
			L"Easy",
			L"肩慣らしにはちょうどいい。",
			COLOR_EASY,
			ChamberAnimSpec(EASY_OUTER_ROT_SPEED, ZERO_SPEED, EASY_FLOAT_AMP, EASY_FLOAT_SPEED)
		),

		/* Hard（橙）*/
		DifficultyVisualData
		(
			EnDifficulty::enHard,
			CHAMBER_HARD,
			L"Hard",
			L"舐めると返り討ちに遭う。",
			COLOR_HARD,
			ChamberAnimSpec(HARD_OUTER_ROT_SPEED, HARD_INNER_ROT_SPEED, ZERO_SPEED, ZERO_SPEED)
		),

		/* Lunatic（赤）*/
		DifficultyVisualData
		(
			EnDifficulty::enLunastic,
		    CHAMBER_LUNATIC,
			L"Lunatic",
			L"隠し武器を手に取り、限界に挑め。",
			COLOR_LUNATIC,
			ChamberAnimSpec(LUNA_OUTER_ROT_SPEED, LUNA_INNER_ROT_SPEED, ZERO_SPEED, ZERO_SPEED)
		)
	};
}


namespace nsApp
{
	namespace nsUI
	{
		std::shared_ptr<const DifficultyVisualData> DifficultyVisualBank::Get(nsData::EnDifficulty difficulty)
		{
			/* まずバンクの中を探す。*/
			auto it = bank_.find(difficulty);

			/* もう持っていればそのまま返す（新規作成しない）。*/
			if (it != bank_.end())
				return it->second;

			/* なければ新しく作ってバンクに登録してから返す。*/
			bank_[difficulty] = CreateData(difficulty);
			return bank_[difficulty];
		}


		std::shared_ptr<const DifficultyVisualData> DifficultyVisualBank::GetByIndex(int index)
		{
			/* インデックスを難易度列挙値に変換して Get() に委譲する。*/
			return Get(static_cast<nsData::EnDifficulty>((std::max)(0, (std::min)(DIFFICULTY_COUNT - 1, index))));
		}


		const char* DifficultyVisualBank::GetWhiteTexturePath() const
		{
			/* 単色白テクスチャのパスを返す。*/
			return SHARED_PATH_WHITE;
		}


		const char* DifficultyVisualBank::GetCylinderTexturePath() const
		{
			/* 6穴シリンダーテクスチャのパスを返す。*/
			return SHARED_PATH_CYLINDER;
		}


		const char* DifficultyVisualBank::GetSkullTexturePath() const
		{
			/* スカルテクスチャのパスを返す。*/
			return SHARED_PATH_SKULL;
		}


		const char* DifficultyVisualBank::GetMadSkullTexturePath() const
		{
			/* Lunatic 用の炎・ヒビ割れスカルテクスチャのパスを返す。*/
			return SHARED_PATH_MAD_SKULL;
		}


		const char* DifficultyVisualBank::GetSoulTexturePath() const
		{
			/* 抜け出る人魂テクスチャのパスを返す。*/
			return SHARED_PATH_SOUL;
		}


		std::shared_ptr<DifficultyVisualData> DifficultyVisualBank::CreateData(nsData::EnDifficulty difficulty) const
		{
			/* 定義テーブルから指定難易度の共有データを新規作成する。*/
			return std::make_shared<DifficultyVisualData>(DIFFICULTY_MASTER_TABLE[(std::max)(0, (std::min)(DIFFICULTY_COUNT - 1, static_cast<int>(difficulty)))]);
		}

		const char* DifficultyVisualBank::GetHardSkullBasePath() const
		{
			/* Hard 用の通常ドクロ（破裂前）テクスチャのパスを返す。*/
			return HARD_PATH_SKULL_BASE;
		}


		const char* DifficultyVisualBank::GetHardCrackGlowPath() const
		{
			/* Hard 用のヒビ発光テクスチャのパスを返す。*/
			return HARD_PATH_CRACK_GLOW;
		}


		const char* DifficultyVisualBank::GetHardSkullBottomPath() const
		{
			/* Hard 用の下半分ドクロ（破裂後）テクスチャのパスを返す。*/
			return HARD_PATH_SKULL_BOTTOM;
		}


		const char* DifficultyVisualBank::GetHardSkullTopPath() const
		{
			/* Hard 用の吹き飛ぶ頭頂パーツテクスチャのパスを返す。*/
			return HARD_PATH_SKULL_TOP;
		}


		const char* DifficultyVisualBank::GetHardBurstFlashPath() const
		{
			/* Hard 用の破裂閃光フラッシュテクスチャのパスを返す。*/
			return HARD_PATH_BURST_FLASH;
		}


		const char* DifficultyVisualBank::GetHardSkullShardsPath() const
		{
			/* Hard 用の飛び散る破片テクスチャのパスを返す。*/
			return HARD_PATH_SKULL_SHARDS;
		}


		const char* DifficultyVisualBank::GetHardSoulMainPath() const
		{
			/* Hard 用の立ち上る白い魂本体テクスチャのパスを返す。*/
			return HARD_PATH_SOUL_MAIN;
		}


		const char* DifficultyVisualBank::GetHardSoulTrailPath() const
		{
			/* Hard 用の魂の炎軌跡テクスチャのパスを返す。*/
			return HARD_PATH_SOUL_TRAIL;
		}


		const char* DifficultyVisualBank::GetHardSoulParticlesPath() const
		{
			/* Hard 用の舞い上がる火の粉粒子テクスチャのパスを返す。*/
			return HARD_PATH_SOUL_PARTICLES;
		}


		const char* DifficultyVisualBank::GetLunaticCylinderPath() const
		{
			/* Lunatic 用の茨付き6連シリンダーテクスチャのパスを返す。*/
			return LUNATIC_PATH_CYLINDER;
		}


		const char* DifficultyVisualBank::GetLunaticSkullBasePath() const
		{
			/* Lunatic 用の骸骨本体テクスチャのパスを返す。*/
			return LUNATIC_PATH_SKULL_BASE;
		}


		const char* DifficultyVisualBank::GetLunaticSkullThornsPath() const
		{
			/* Lunatic 用の有刺鉄線テクスチャのパスを返す。*/
			return LUNATIC_PATH_SKULL_THORNS;
		}


		const char* DifficultyVisualBank::GetLunaticScreenTearPath() const
		{
			/* Lunatic 用の画面破れ目フレームテクスチャのパスを返す。*/
			return LUNATIC_PATH_SCREEN_TEAR;
		}


		const char* DifficultyVisualBank::GetLunaticEyeBasePath() const
		{
			/* Lunatic 用の第三の目ベーステクスチャのパスを返す。*/
			return LUNATIC_PATH_EYE_BASE;
		}


		const char* DifficultyVisualBank::GetLunaticEyePupilPath() const
		{
			/* Lunatic 用の第三の目瞳孔テクスチャのパスを返す。*/
			return LUNATIC_PATH_EYE_PUPIL;
		}
	}
}