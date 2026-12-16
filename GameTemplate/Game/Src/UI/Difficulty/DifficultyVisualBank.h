#pragma once
#include <map>
#include <memory>
#include "Src/Data/Status/DifficultySetting.h"

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @file    DifficultyVisualBank.h
		 * @brief   難易度選択 UI で共有する不変データ（内因的状態）とバンクの宣言。
		 * @details 同じ難易度の表示設定やアニメ設定を何度も作らず、DifficultyVisualBank に
		 *          1つだけ保持して std::shared_ptr<const ...> で共有する（Flyweight パターン）。
		 * @author  Yamaguchi Hayato
		 * @date    2026/12/12: 新規作成日。
		 */

		/**
		 * @brief 12時穴内アニメーションの難易度別パラメータ（内因的状態の一部）。
		 */
		struct ChamberAnimSpec
		{
			/**
			 * @brief デフォルトコンストラクタ。
			 */
			ChamberAnimSpec() = default;

			/**
			 * @brief 全パラメータ指定コンストラクタ。
			 * @param outerSpeed 外枠フレームの回転速度（度/秒）。
			 * @param innerSpeed 内枠フレームの回転速度（度/秒）。
			 * @param pulseAmp   コアの脈動・浮遊の振幅。
			 * @param pulseSpeed コアの脈動・浮遊の速度。
			 */
			ChamberAnimSpec(float outerSpeed,float innerSpeed,float pulseAmp,float pulseSpeed)
				:outerRotSpeed(outerSpeed)
				, innerRotSpeed(innerSpeed)
				, corePulseAmp(pulseAmp)
				, corePulseSpeed(pulseSpeed)
			{
			}

			float outerRotSpeed = 0.0f;		//!< 外枠フレームの回転速度（度/秒）。
			float innerRotSpeed = 0.0f;		//!< 内枠フレームの回転速度（度/秒）。
			float corePulseAmp = 0.0f;		//!< コアの脈動・浮遊の振幅。
			float corePulseSpeed = 0.0f;	//!< コアの脈動・浮遊の速度。
		};

		/**
		 * @brief 1難易度あたりの共有ビジュアルデータ（Flyweight 本体・読むだけ）。
		 */
		struct DifficultyVisualData
		{
			/**
			 * @brief デフォルトコンストラクタ。
			 */
			DifficultyVisualData() = default;

			/**
			 * @brief 全パラメータ指定コンストラクタ。
			 * @param diff       対象の難易度列挙値。
			 * @param chamberIdx 6穴シリンダー上の対応穴番号（0～5）。
			 * @param dispName   画面に表示する難易度名。
			 * @param dispDesc   画面に表示する難易度説明文。
			 * @param color      シリンダーと穴内演出のテーマカラー。
			 * @param spec       12時穴内アニメーションの固有パラメータ。
			 */
			DifficultyVisualData(nsData::EnDifficulty diff,int chamberIdx,const wchar_t* dispName,const wchar_t* dispDesc,const Vector4& color,const ChamberAnimSpec& spec)
				: difficulty(diff)
				, chamberIndex(chamberIdx)
				, name(dispName)
				, description(dispDesc)
				, themeColor(color)
				, animSpec(spec)
			{
			}

			nsData::EnDifficulty difficulty = nsData::EnDifficulty::enEasy;	//!< 対象の難易度列挙値。
			int chamberIndex = 0;											//!< 6穴シリンダー上の対応穴番号（0～5）。
			const wchar_t* name = L"";										//!< 画面に表示する難易度名。
			const wchar_t* description = L"";								//!< 画面に表示する難易度説明文。
			Vector4 themeColor = Vector4::White;							//!< シリンダーと穴内演出のテーマカラー。
			ChamberAnimSpec animSpec{};										//!< 12時穴内アニメーションの固有パラメータ。
		};

		/**
		 * @brief 難易度ビジュアルデータの銀行クラス（Flyweight バンク）。
		 * @details まずバンク内を探し、既にあればそれを返し、無ければ生成して登録してから返す。
		 */
		class DifficultyVisualBank
		{
		public:
			/* コンストラクタとデストラクタ。*/
			DifficultyVisualBank() = default;
			~DifficultyVisualBank() = default;


		public:
			/**
			 * @brief  指定難易度の共有ビジュアルデータを取得する（読むだけの const 共有ポインタ）。
			 * @param  difficulty 取得したい難易度。
			 * @return 共有されている DifficultyVisualData への const shared_ptr。
			 */
			std::shared_ptr<const DifficultyVisualData> Get(nsData::EnDifficulty difficulty);

			/**
			 * @brief  インデックス指定で共有ビジュアルデータを取得する。
			 * @param  index 難易度インデックス（0～enCount-1）。
			 * @return 共有されている DifficultyVisualData への const shared_ptr。
			 */
			std::shared_ptr<const DifficultyVisualData> GetByIndex(int index);

			/**
			 * @brief  共通の単色白テクスチャパスを取得する。
			 * @return white.dds のファイルパス。
			 */
			const char* GetWhiteTexturePath() const;

			/**
			 * @brief  共通の6穴シリンダーテクスチャパスを取得する。
			 * @return cylinder.DDS のファイルパス。
			 */
			const char* GetCylinderTexturePath() const;

			/**
			 * @brief 共通の通常ドクロ画像テクスチャパスを取得する。
			 * @return skull.DDS のファイルパス。
			 */
			const char* GetSkullTexturePath() const;

			/**
			 * @brief  Lunatic 用の炎・ヒビ割れドクロ画像テクスチャパスを取得する。
			 * @return scull_soul.DDS のファイルパス。
			 */
			const char* GetMadSkullTexturePath() const;

			/**
			 * @brief  抜け出る人魂画像テクスチャパスを取得する。
			 * @return Seoul.DDS のファイルパス。
			 */
			const char* GetSoulTexturePath() const;

			/**
			 * @brief  Hard 用の通常ドクロ（破裂前）テクスチャパスを取得する。
			 * @return hard_skull_base.dds のファイルパス。
			 */
			const char* GetHardSkullBasePath() const;

			/**
			 * @brief  Hard 用のヒビ発光テクスチャパスを取得する。
			 * @return hard_crack_glow.dds のファイルパス。
			 */
			const char* GetHardCrackGlowPath() const;

			/**
			 * @brief  Hard 用の下半分ドクロ（破裂後）テクスチャパスを取得する。
			 * @return hard_skull_bottom.dds のファイルパス。
			 */
			const char* GetHardSkullBottomPath() const;

			/**
			 * @brief  Hard 用の吹き飛ぶ頭頂パーツテクスチャパスを取得する。
			 * @return hard_skull_top.dds のファイルパス。
			 */
			const char* GetHardSkullTopPath() const;

			/**
			 * @brief  Hard 用の破裂閃光フラッシュテクスチャパスを取得する。
			 * @return hard_burst_flash.dds のファイルパス。
			 */
			const char* GetHardBurstFlashPath() const;

			/**
			 * @brief  Hard 用の飛び散る破片テクスチャパスを取得する。
			 * @return hard_skull_shards.dds のファイルパス。
			 */
			const char* GetHardSkullShardsPath() const;

			/**
			 * @brief  Hard 用の立ち上る白い魂本体テクスチャパスを取得する。
			 * @return hard_soul_main.dds のファイルパス。
			 */
			const char* GetHardSoulMainPath() const;

			/**
			 * @brief  Hard 用の魂の炎軌跡テクスチャパスを取得する。
			 * @return hard_soul_trail.dds のファイルパス。
			 */
			const char* GetHardSoulTrailPath() const;

			/**
			 * @brief  Hard 用の舞い上がる火の粉粒子テクスチャパスを取得する。
			 * @return hard_soul_particles.dds のファイルパス。
			 */
			const char* GetHardSoulParticlesPath() const;
			/**
			 * @brief  Lunatic 用の茨付き6連シリンダーテクスチャパスを取得する。
			 * @return cylinder_lunastic.dds のファイルパス。
			 */
			const char* GetLunaticCylinderPath() const;

			/**
			 * @brief  Lunatic 用の骸骨本体テクスチャパスを取得する。
			 * @return lunatic_skull_base.dds のファイルパス。
			 */
			const char* GetLunaticSkullBasePath() const;

			/**
			 * @brief  Lunatic 用の有刺鉄線テクスチャパスを取得する。
			 * @return lunatic_skull_thorns.dds のファイルパス。
			 */
			const char* GetLunaticSkullThornsPath() const;

			/**
			 * @brief  Lunatic 用の画面破れ目フレームテクスチャパスを取得する。
			 * @return lunatic_screen_tear.dds のファイルパス。
			 */
			const char* GetLunaticScreenTearPath() const;

			/**
			 * @brief  Lunatic 用の第三の目ベーステクスチャパスを取得する。
			 * @return lunatic_eye_base.dds のファイルパス。
			 */
			const char* GetLunaticEyeBasePath() const;

			/**
			 * @brief  Lunatic 用の第三の目瞳孔テクスチャパスを取得する。
			 * @return lunatic_eye_pupil.dds のファイルパス。
			 */
			const char* GetLunaticEyePupilPath() const;

			/*!
			 * @brief  Lunatic 演出用の両手テクスチャパスを取得する（2048x2048）。
			 * @return テクスチャパス文字列。
			 */
			const char* GetLunaticHandPath() const { return "Assets/image/Difficulty/lunatic_hand.DDS"; }

			/*!
			 * @brief  Lunatic 演出用の画面裂け目テクスチャパスを取得する（2048x2048）。
			 * @return テクスチャパス文字列。
			 */
			const char* GetLunaticScreenRiftPath() const { return "Assets/image/Difficulty/lunatic_screen_rift..DDS"; }

			/**
			 * @brief   Lunatic 眼が閉じたテクスチャパスを取得する（2048x2048）。
			 * @return 
			 */
			const char* GetLunaticEyeClosedPath() const { return "Assets/image/Difficulty/lunatic_eye_closed.dds"; }


		private:
			/**
			 * @brief  バンクに未登録だった難易度の共有データを定義テーブルから新規作成する。
			 * @param  difficulty 作成対象の難易度。
			 * @return 新規作成した DifficultyVisualData の shared_ptr。
			 */
			std::shared_ptr<DifficultyVisualData> CreateData(nsData::EnDifficulty difficulty) const;


		private:
			std::map<nsData::EnDifficulty, std::shared_ptr<DifficultyVisualData>> bank_;	//!< 難易度ごとの共有データ保管マップ。
		};
	}
}