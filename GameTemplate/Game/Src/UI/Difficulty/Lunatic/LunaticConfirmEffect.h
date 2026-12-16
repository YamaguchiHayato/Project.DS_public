#pragma once
#include "Src/UI/Difficulty/DifficultyVisualBank.h"
#include "LunaticEffectSprite.h"
#include "Src/UI/InGame/UIBase.h"
#include "Src/Sound/SoundManager.h"


namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @file    LunaticConfirmEffect.h
		 * @brief   Lunatic 決定後の特殊演出（渦巻き吸い込み→ドクン衝撃波→バリバリ亀裂→第三の目）クラスの宣言。
		 * @details 役割ごとに分割したシェーダースプライト（渦巻き・亀裂・裂け目マスク・眼光）と
		 *          2048x2048 基準の目パーツ（白目/外枠・瞳孔/虹彩）を組み合わせて制御する。
		 * @author  Yamaguchi Hayato
		 * @date    2026/12/15: 新規作成日。
		 * @date	   2026/12/16: 鼓動 SE と波打つ衝撃波リングを追加。	
		 */
		class LunaticConfirmEffect
		{
		public:
			/* コンストラクタとデストラクタ。*/
			LunaticConfirmEffect() = default;
			~LunaticConfirmEffect() = default;


		public:
			/**
			 * @brief 決定後演出用の UI パーツと各役割のシェーダースプライトを構築する。
			 * @param canvas パーツ登録先の UICanvas。
			 * @param bank   テクスチャパス取得用の共有バンク。
			 */
			void Initialize(UICanvas& canvas, const DifficultyVisualBank& bank);

			/**
			 * @brief 決定後演出を開始する（タイマー・フラグを初期化）。
			 */
			void StartSequence();

			/**
			 * @brief 毎フレームのタイムライン更新を行う。
			 * @param deltaTime フレーム経過時間（秒）。
			 */
			void Update(float deltaTime);

			/**
			 * @brief 各シェーダースプライトの 2D 描画登録を行う。
			 * @param rc 描画に使用するレンダーコンテキスト。
			 */
			void Render(RenderContext& rc);

			/**
			 * @brief 吸い込み中に画面全体へ表示する渦巻きシェーダーを更新する。
			 * @param timeSec      演出開始からの経過秒（秒）。
			 * @param prog         渦の引き込み・ねじれ進行度（0.0～1.0）。
			 * @param centerYUv    渦の中心 UV_Y 座標（0.0～1.0）。
			 */
			void UpdateVortexOverlay(float timeSec, float prog, float centerYUv = 0.46f);

			/**
			 * @brief 吸い込み中に UI・文字の見た目を渦巻き状にねじりながら引き込むスプライトを更新する。
			 * @param timeSec   演出開始からの経過秒（秒）。
			 * @param prog      吸い込み・ねじれの進行度（0.0～1.0）。
			 * @param centerYUv 渦の中心 UV_Y 座標（0.0～1.0）。
			 */
			void UpdateSwirlSuction(float timeSec, float prog, float centerYUv = 0.46f);

			/**
			 * @brief 
			 */
			void UpdatePhaseSurgeThenBlack();


			/**
			 * @brief  演出が最後まで完了し、本編へ遷移してよいかを取得する。
			 * @return 完了していれば true。
			 */
			inline bool IsFinished() const
			{
				return isFinished_;
			}

			/**
			 * @brief  吸い込みスケール係数（1.0→0.0）を取得する。
			 * @return 吸い込みスケール値。
			 */
			inline float GetSuctionScale() const
			{
				return suctionScale_;
			}


		private:
			/**
			 * @brief 全演出パーツと全シェーダースプライトを非表示・無効化する。
			 */
			void HideAllParts();

			/**
			 * @brief 吸い込み後フェーズ：鼓動「ドクン」SE と波打つ衝撃波を更新する。
			 */
			void UpdatePhase2Heartbeat();

			/**
			 * @brief 破れフェーズ：「バリバリバリ」と走る亀裂・裂け目マスク・破片を更新する。
			 */
			void UpdatePhase3ScreenTear();

			/**
			 * @brief 第三の目フェーズ：左右見渡し → かっぴらき → 眼光フレアを更新する。
			 */
			void UpdatePhase4ThirdEye();


		private:
			/* UI キャンバス上のパーツ（奥→手前）。*/
			ImageUI* pBlackBg_ = nullptr;							//!< 暗転・ベース用の黒背景。
			ImageUI* pEyeBase_ = nullptr;							//!< 第三の目（白目・外枠・血管／2048x2048 基準）。
			ImageUI* pEyePupil_ = nullptr;							//!< 第三の目（虹彩・瞳孔／2048x2048 基準）。
			ImageUI* pRedShards_ = nullptr;							//!< 破れ時に飛散する赤い破片。
			ImageUI* pFlashOverlay_ = nullptr;						//!< 「ドクン」の波打つ衝撃波リング用。
			ImageUI* pScreenRift_ = nullptr;				        //!< 画面の裂け目フレーム（2048x2048）。
			ImageUI* pHandImage_ = nullptr;							//!< 裂け目をこじ開ける両手（2048x2048）。

			/* 役割ごとに分割したシェーダースプライト。*/
			LunaticEffectSprite vortexSprite_{};					//!< 画面全体を巻き込む渦巻き（LunaticVortex.fx）。
			LunaticEffectSprite crackSprite_{};						//!< 走る亀裂ライン（LunaticCrack.fx）。
			LunaticEffectSprite tearMaskSprite_{};					//!< ギザギザ裂け目くり抜き黒マスク（LunaticTearMask.fx）。
			LunaticEffectSprite eyeFlareSprite_{};					//!< 第三の目から広がる眼光（LunaticEyeFlare.fx）。
			LunaticEffectSprite swirlWarpSprite_{};					//!< 渦巻き状にねじり吸い込むシェーダースプライト（LunaticSwirlWarp.fx）。
			LunaticEffectSprite heartbeatWaveSprite_{};				//!< 「ドクン」波打つ波動リング用シェーダースプライト。
			LunaticEffectSprite eyeClosedSprite_;					//!< 閉じた目を上下にめくるシェーダースプライト。

			SoundHandle heartbeatHandle_ = INVALID_SOUND_HANDLE;	//!< 「ドクン」鼓動 SE の再生ハンドル。

			bool isPlaying_ = false;								//!< 演出再生中かどうか。
			bool isFinished_ = false;								//!< 演出が完了したかどうか。
			bool beatPlayed_ = false;								//!< 「ドクン」鼓動 SE 再生済みフラグ。
			bool tearPlayed_ = false;								//!< 「バリバリ」破れ SE 再生済みフラグ。
			bool holdPlayed_ = false;

			float timer_ = 0.0f;									//!< 吸い込み完了後の経過時間（秒）。
			float suctionScale_ = 1.0f;								//!< 吸い込みスケール（1.0→0.0）。
			float shakeX_ = 0.0f;									//!< 破れ時の画面シェイク X オフセット（px）。
			float shakeY_ = 0.0f;									//!< 破れ時の画面シェイク Y オフセット（px）。
		};
	}
}