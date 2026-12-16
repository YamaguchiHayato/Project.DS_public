#pragma once
#include <algorithm>
#include <cstdint>

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @file    LunaticEffectSprite.h
		 * @brief   Lunatic 決定後演出のシェーダー制御用 2D 描画クラスの宣言。
		 * @details IRender 経由で 2D 描画を行い、各役割ごとの .fx（b1）へ
		 *          演出進行パラメータとトランスフォームを毎フレーム渡す。
		 * @author  Yamaguchi Hayato
		 * @date    2026/12/15: 新規作成日。
		 */
		class LunaticEffectSprite : public IRender
		{
		public:
			/* 演出進行時にシェーダーへ渡すモード識別子。*/
			enum class EnEffectMode : uint8_t
			{
				None = 0,		//!< エフェクト無効（通常描画）。
				RedCrack = 1,	//!< 亀裂ライン演出。
				TearMask = 2,	//!< 裂け目くり抜き黒マスク演出。
				EyeFlare = 3,	//!< 第三の目からの眼光フレア演出。
				Vortex = 4,		//!< 画面全体を巻き込む渦巻き演出。
			};


		public:
			/* コンストラクタとデストラクタ。*/
			LunaticEffectSprite() = default;
			virtual ~LunaticEffectSprite() = default;


		public:
			/**
			 * @brief 拡張定数バッファ付きのシェーダースプライトを初期化する。
			 * @param filePath ベーステクスチャ（white.dds 等）のパス。
			 * @param w        描画横幅（px）。
			 * @param h        描画縦幅（px）。
			 * @param fxPath   使用するシェーダー（.fx）ファイルのパス。
			 * @param blend    アルファブレンドモード。
			 */
			void InitEffect(const char* filePath, float w, float h, const char* fxPath, AlphaBlendMode blend);

			/**
			 * @brief シェーダー b1 へ送る演出パラメータを更新する。
			 * @param timeSec      演出開始からの経過秒（秒）。
			 * @param mode         現在の演出モード（互換・管理用）。
			 * @param progress     演出の進行度・強度（0.0～1.0）。
			 * @param centerYUv    中心基準の UV_Y 座標（0.0～1.0）。
			 */
			void SetEffectParam(float timeSec, EnEffectMode mode, float progress, float centerYUv = 0.46f);

			/**
			 * @brief スプライトの座標・回転・スケール・乗算カラーを更新する。
			 * @param pos      描画座標（中央原点、上が+Y）。
			 * @param rot      Z 回転クォータニオン。
			 * @param scale    スケール倍率。
			 * @param mulColor 乗算カラー。
			 */
			void UpdateTransform(const Vector3& pos, const Quaternion& rot, const Vector3& scale, const Vector4& mulColor);

			/**
			 * @brief 2D レンダーキューへ描画を登録する。
			 * @param rc レンダーコンテキスト。
			 */
			void Draw(RenderContext& rc);

			/**
			 * @brief 表示・有効フラグを設定する。
			 * @param active 有効なら true。
			 */
			inline void SetActive(bool active)
			{
				isActive_ = active;
			}

			/**
			 * @brief  表示・有効フラグを取得する。
			 * @return 有効なら true。
			 */
			inline bool IsActive() const
			{
				return isActive_;
			}


		private:
			/**
			 * @brief 2D 描画本体。レンダリングエンジンから呼ばれる。
			 * @param rc レンダーコンテキスト。
			 */
			void OnRender2D(RenderContext& rc) override;


		private:
			/**
			 * @struct EffectCB
			 * @brief  分割した各 .fx（VortexCB / CrackCB / TearMaskCB / EyeFlareCB）と
			 *         同一レイアウトの拡張定数バッファ。
			 */
			struct EffectCB
			{
				float timeSec = 0.0f;			//!< 演出開始からの経過秒（秒）。
				float progress = 0.0f;			//!< 演出進行度・強度（0.0～1.0）。
				float centerYUv = 0.46f;		//!< エフェクト中心の UV_Y 座標（0.0～1.0）。
				float pad = 0.0f;				//!< 16バイト境界合わせ用パディング。
			};


		private:
			Sprite sprite_{};						//!< 専用 .fx を適用するスプライト。
			EffectCB cb_{};							//!< b1 へバインドする拡張定数バッファ。
			EnEffectMode mode_ = EnEffectMode::None;//!< 現在の演出モード。
			Vector2 pivot_ = { 0.5f, 0.5f };		//!< スプライトの中心ピボット。
			bool isActive_ = false;					//!< 描画・更新を行うかどうか。
		};
	}
}