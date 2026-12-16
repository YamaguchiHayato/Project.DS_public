#pragma once
#include <array>
#include <memory>
#include "DifficultyVisualBank.h"
#include "Src/UI/InGame/UIBase.h"


namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @file    ChamberAnimator.h
		 * @brief   12時の薬室（穴）内部の難易度別アニメーション演出クラスの宣言。
		 * @details バンクから受け取った不変の共有データ（DifficultyVisualData）と、
		 *          自身で持つ再生タイマー・現在座標（外因的状態）を組み合わせて穴内パーツを動かす。
		 * @author  Yamaguchi Hayato
		 * @date    2026/12/12: 新規作成日。
		 * @date	   2026/12/13: Hard 用の火の粉パーツを追加。
		 */
		class ChamberAnimator
		{
		public:
			/* コンストラクタとデストラクタ。*/
			ChamberAnimator() = default;
			~ChamberAnimator() = default;


		public:
			/**
			 * @brief 穴内アニメーション用パーツを既存の CreateUI 手順で構築する。
			 * @param canvas パーツ登録先の UICanvas。
			 * @param bank   テクスチャパス取得用の共有バンク。
			 */
			void Initialize(UICanvas& canvas, const DifficultyVisualBank& bank);

			/**
			 * @brief 12時位置へ到着した瞬間の衝撃波演出タイマーをリセットする。
			 */
			void TriggerArrivalBurst();

			/**
			 * @brief 毎フレームの穴内アニメーションを更新する。
			 * @param deltaTime  フレーム経過時間（秒）。
			 * @param centerPos  12時の穴の現在中心座標（外因的状態）。
			 * @param focus      12時位置への接近度（0.0～1.0）。
			 * @param isRotating シリンダー本体が回転補間中かどうか。
			 * @param pData      バンクから借りた共有ビジュアルデータ（読むだけ）。
			 */
			void Update(float deltaTime, const Vector2& centerPos, float focus, bool isRotating, const std::shared_ptr<const DifficultyVisualData>& pData);


		private:
			/**
			 * @brief 到着時衝撃波リングの UI を構築する。
			 * @param canvas       パーツ登録先の UICanvas。
			 * @param cylinderPath 6穴シリンダーテクスチャのパス。
			 */
			void CreateShockwave(UICanvas& canvas, const char* cylinderPath);

			/**
			 * @brief 外側・内側の回転フレーム UI を構築する。
			 * @param canvas    パーツ登録先の UICanvas。
			 * @param whitePath 単色白テクスチャのパス。
			 */
			void CreateFrames(UICanvas& canvas, const char* whitePath);

			/**
			 * @brief 十字照準・スパイク用の放射ライン UI を構築する。
			 * @param canvas    パーツ登録先の UICanvas。
			 * @param whitePath 単色白テクスチャのパス。
			 */
			void CreateLines(UICanvas& canvas, const char* whitePath);

			/**
			 * @brief 周囲を周回する軌道光点 UI を構築する。
			 * @param canvas    パーツ登録先の UICanvas。
			 * @param whitePath 単色白テクスチャのパス。
			 */
			void CreateOrbitDots(UICanvas& canvas, const char* whitePath);

			/**
			 * @brief 中央メインドクロ・Lunatic用狂気ドクロ・人魂 UI を構築する。
			 * @param canvas パーツ登録先の UICanvas。
			 * @param bank   テクスチャパス取得用の共有バンク。
			 */
			void CreateCores(UICanvas& canvas, const DifficultyVisualBank& bank);

			/**
			 * @brief Hard 用の9パーツ構成 UI を描画順（奥から手前）に構築する。
			 * @param canvas パーツ登録先の UICanvas。
			 * @param bank   テクスチャパス取得用の共有バンク。
			 */
			void CreateHardParts(UICanvas& canvas, const DifficultyVisualBank& bank);

			/**
			 * @brief Lunatic 選択中（フェーズ0）の骸骨・有刺鉄線 UI を構築する。
			 * @param canvas パーツ登録先の UICanvas。
			 * @param bank   テクスチャパス取得用の共有バンク。
			 */
			void CreateLunaticParts(UICanvas& canvas, const DifficultyVisualBank& bank);

			/**
			 * @brief すべての穴内パーツを非表示にする。
			 */
			void HideAllParts();

			/**
			 * @brief 12時到着時の衝撃波リング演出を更新する。
			 * @param deltaTime  フレーム経過時間（秒）。
			 * @param centerPos  12時の穴の現在中心座標（外因的状態）。
			 * @param focus      12時位置への接近度（0.0～1.0）。
			 * @param isRotating シリンダー本体が回転補間中かどうか。
			 * @param themeColor 難易度ごとのテーマカラー。
			 */
			void UpdateShockwave(float deltaTime, const Vector2& centerPos, float focus, bool isRotating, const Vector4& themeColor);

			/**
			 * @brief Tutorial（緑）：精密照準ロックオン演出を更新する。
			 * @param centerPos 12時の穴の現在中心座標（外因的状態）。
			 * @param focus     12時位置への接近度（0.0～1.0）。
			 * @param data      バンクから借りた共有ビジュアルデータ（読むだけ）。
			 */
			void UpdateTutorialAnim(const Vector2& centerPos, float focus, const DifficultyVisualData& data);

			/**
			 * @brief Easy（青）：穏やかな浮遊＆周回軌道演出を更新する。
			 * @param centerPos 12時の穴の現在中心座標（外因的状態）。
			 * @param focus     12時位置への接近度（0.0～1.0）。
			 * @param data      バンクから借りた共有ビジュアルデータ（読むだけ）。
			 */
			void UpdateEasyAnim(const Vector2& centerPos, float focus, const DifficultyVisualData& data);

			/**
			 * @brief Hard（橙）：ヒビ発光→頭頂破裂→魂出現のパーツ別60fps演出を更新する。
			 * @param centerPos 12時の穴の現在中心座標（外因的状態）。
			 * @param focus     12時位置への接近度（0.0～1.0）。
			 * @param data      バンクから借りた共有ビジュアルデータ（読むだけ）。
			 */
			void UpdateHardAnim(const Vector2& centerPos, float focus, const DifficultyVisualData& data);

			/**
			 * @brief Lunatic（赤）：魂抜け＋振動＋高速逆回転の狂気演出を更新する。
			 * @param centerPos 12時の穴の現在中心座標（外因的状態）。
			 * @param focus     12時位置への接近度（0.0～1.0）。
			 * @param data      バンクから借りた共有ビジュアルデータ（読むだけ）。
			 */
			void UpdateLunaticAnim(const Vector2& centerPos, float focus, const DifficultyVisualData& data);


		private:
			using AnimUpdateFunc = void (ChamberAnimator::*)(const Vector2&, float, const DifficultyVisualData&);	//!< 難易度別更新関数の型。

			static constexpr int DIFFICULTY_COUNT = static_cast<int>(nsData::EnDifficulty::enCount);	//!< 難易度の総数（4）。
			static constexpr int CROSS_LINE_COUNT = 4;	//!< 十字照準・放射スパイクラインの本数（上下左右）。
			static constexpr int ORBIT_DOT_COUNT = 2;	//!< 周囲を周回する軌道光点の数。
			static constexpr int HARD_SPARK_COUNT = 8;	//!< Hard 時に周囲へ舞い上がる白いひし形火の粉の数。

			std::array<ImageUI*, CROSS_LINE_COUNT> crossLines_{};	//!< 十字照準・スパイク用の放射ライン。
			std::array<ImageUI*, ORBIT_DOT_COUNT> orbitDots_{};		//!< 周囲を周回する軌道光点。
			std::array<ImageUI*, HARD_SPARK_COUNT> hardSparks_{};	//!< 周囲へ舞い上がる白いひし形の火の粉（white.dds）。

			ImageUI* pShockwave_ = nullptr;							//!< 12時到達時に広がる衝撃波リング。
			ImageUI* pOuterFrame_ = nullptr;						//!< 外側で回転する菱形ケージ枠。
			ImageUI* pInnerFrame_ = nullptr;						//!< 内側で逆回転する菱形フレーム。
			ImageUI* pMainCore_ = nullptr;							//!< 中央で脈動・振動するメインコア。
			ImageUI* pMadCore_ = nullptr;							//!< Lunatic 用のヒビ割れドクロ。
			ImageUI* pSubCore_ = nullptr;							//!< 背後で回転する残像ドクロ。
			ImageUI* pSoulGhost_ = nullptr;							//!< ドクロから上へ抜け出して消える人魂（soul.DDS）。

			/* Hard 専用パーツ（描画順：奥から手前へ）。*/
			ImageUI* pHardSoulTrail_ = nullptr;						//!< 魂の炎軌跡（奥）。
			ImageUI* pHardSoulMain_ = nullptr;						//!< 立ち上る白い魂本体。
			ImageUI* pHardSkullBase_ = nullptr;						//!< 割れる前の通常ドクロ。
			ImageUI* pHardSkullBottom_ = nullptr;					//!< 割れた後の下半分ドクロ。
			ImageUI* pHardSkullTop_ = nullptr;						//!< 吹き飛ぶ頭頂パーツ。
			ImageUI* pHardCrackGlow_ = nullptr;						//!< ヒビの発光。
			ImageUI* pHardBurstFlash_ = nullptr;					//!< 破裂瞬間の閃光。
			ImageUI* pHardSkullShards_ = nullptr;					//!< 飛び散る破片。
			ImageUI* pHardSoulParticles_ = nullptr;					//!< 舞い上がる火の粉粒子。

			/* Lunatic 選択中（フェーズ0）専用パーツ（描画順：奥から手前へ）。*/
			ImageUI* pLunaticSkullBase_ = nullptr;					//!< 小刻みに震える赤黒い骸骨本体。
			ImageUI* pLunaticSkullThorns_ = nullptr;				//!< 骸骨に巻き付いて脈動する有刺鉄線。

			std::array<AnimUpdateFunc, DIFFICULTY_COUNT> animUpdateFuncs_ = {
				&ChamberAnimator::UpdateTutorialAnim,
				&ChamberAnimator::UpdateEasyAnim,
				&ChamberAnimator::UpdateHardAnim,
				&ChamberAnimator::UpdateLunaticAnim
			};														//!< 難易度インデックスに対応する更新関数テーブル。

			float animTimer_ = 0.0f;								//!< 演出用の累積経過時間（外因的状態）。
			float arrivalBurstTimer_ = 0.0f;						//!< 到着衝撃波の経過時間（外因的状態）。
			float hardSeqTimer_ = 0.0f;								//!< Hard 到達からの経過時間（段階演出用）。
			Quaternion workRot_ = Quaternion::Identity;				//!< 各パーツの回転適用に使用するワーククォータニオン。
			float shakeX_ = 0.0f;									//!< 横方向振動・衝撃ブレオフセット（px）。
			float shakeY_ = 0.0f;									//!< 縦方向振動・衝撃ブレオフセット（px）。
			float flicker_ = 1.0f;									//!< Lunatic 時の明滅輝度係数。
			float soulRate_ = 0.0f;									//!< 魂抜けサイクル進行率（0.0～1.0）。
			float soulEase_ = 0.0f;									//!< 魂抜けイージング進行率。
			float soulOffsetX_ = 0.0f;								//!< 魂残像横揺れオフセット（px）。
			float sparkRate_ = 0.0f;								//!< 火の粉の進行率ワーク。
			float sparkAngle_ = 0.0f;
			float sparkDist_ = 0.0f;
			float sparkSize_ = 0.0f;
		};
	}
}