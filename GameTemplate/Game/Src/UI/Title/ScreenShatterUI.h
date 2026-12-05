#pragma once
#include <algorithm>

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @file    ScreenShatterUI.h
		 * @brief   タイトル／メニューで START 決定直後に再生する銃撃＆画面割れ演出。
		 * @details ヒビと白フラッシュは ScreenShatter.fx（IRender経由2D描画）、
		 *          飛び破片と暗転幕は white.dds のみで構成する。新規画像アセットは追加しない。
		 * @author  Yamaguchi Hayato
		 * @date    2026/12/04: 新規作成日。
		 * @date    2026/12/04: IRender経由の2D描画統一、鋭利ガラス破片化、画面シェイクを追加。
		 * @date    2026/12/05: マジックナンバー定数化、コメント補完、破片・スプライト単位のヘルパー関数化。
		 */
		class ScreenShatterUI : public IRender
		{
		public:
			/** 飛び散る破片の個数。*/
			static constexpr int kShardCount = 36;


		public:
			/* コンストラクタとデストラクタ。*/
			ScreenShatterUI() = default;
			virtual ~ScreenShatterUI() = default;


		public:
			/**
			 * @brief 全スプライトとシェーダー定数バッファを初期化する。Play 前に1回呼ぶ。
			 */
			void Init();

			/**
			 * @brief 着弾座標を指定して演出を開始し、銃声SEを1回再生する。
			 * @param impactPos 画面座標（中央原点、上が+Y）。START行付近を渡す。
			 */
			void Play(const Vector2& impactPos);

			/**
			 * @brief タイムラインを進める。
			 * @param deltaTime フレーム差分秒。内部で最大 0.05 にクランプする。
			 */
			void Update(float deltaTime);

			/**
			 * @brief 描画キューへ登録する。シーンの Render 末尾（最前面）で呼ぶこと。
			 * @param rc レンダーコンテキスト。
			 */
			void Draw(RenderContext& rc);

			/**
			 * @brief  演出再生中か。
			 * @return 再生中なら true。
			 */
			inline bool IsPlaying() const
			{
				return playing_;
			}

			/**
			 * @brief  暗転まで完了したか。
			 * @return 完了していれば true。
			 */
			inline bool IsFinished() const
			{
				return finished_;
			}


		private:
			/**
			 * @brief 2D描画本体。レンダリングエンジンから呼ばれる。
			 * @param rc レンダーコンテキスト。
			 */
			void OnRender2D(RenderContext& rc) override;


		private:
			/**
			 * @struct ShatterCB
			 * @brief  ScreenShatter.fx の b1 に渡す定数。並べを fx 側と一致させること。
			 */
			struct ShatterCB
			{
				Vector2 impactUV = Vector2::Zero;	//!< 着弾UV（0〜1）。
				float timeSec = 0.0f;				//!< 経過秒。
				float crackLen = 0.0f;				//!< ヒビの伸び（0〜1）。
				float flash = 0.0f;					//!< 白フラッシュ強度（0〜1）。
				float crackAlpha = 0.0f;			//!< ヒビの不透明度（0〜1）。
				Vector2 pad = Vector2::Zero;		//!< 16バイト整列用。
			};

			/**
			 * @struct Shard
			 * @brief  飛び散るガラス破片1個分。
			 */
			struct Shard
			{
				Sprite sprite;						//!< white.dds の破片スプライト。
				Vector2 pos = Vector2::Zero;		//!< 画面座標。
				Vector2 vel = Vector2::Zero;		//!< 速度（px/秒）。
				float rot = 0.0f;					//!< Z回転（ラジアン）。
				float rotSpeed = 0.0f;				//!< 角速度（ラジアン/秒）。
				float alpha = 0.0f;					//!< 現在の不透明度。
				float baseAlpha = 0.65f;			//!< ガラスの基準透明度（半透明〜ハイライト）。
			};


		private:
			/**
			 * @brief 全画面用スプライト（ヒビ層・暗転幕）を初期化する。
			 * @param sprite       初期化対象のスプライト参照。
			 * @param fxPath       使用するシェーダーパス。
			 * @param cb           拡張定数バッファへのポインタ（不要なら nullptr）。
			 * @param cbSize       拡張定数バッファのサイズ（不要なら 0）。
			 * @param initialColor 初期乗算カラー。
			 */
			void InitFullscreenSprite(Sprite& sprite, const char* fxPath, void* cb, UINT cbSize, const Vector4& initialColor);

			/**
			 * @brief 破片1個分のサイズ・角度・基準透明度とスプライトを初期化する。
			 * @param shard 初期化対象の破片参照。
			 * @param index 破片インデックス（決定的な乱数種に使用）。
			 */
			void InitShard(Shard& shard, int index);

			/**
			 * @brief 破片1個分を着弾点周辺へ配置し、飛散前の非表示状態へ戻す。
			 * @param shard リセット対象の破片参照。
			 * @param index 破片インデックス。
			 */
			void ResetShard(Shard& shard, int index);

			/**
			 * @brief タメ終了時に破片1個分へ外向きの放射初速と回転速度を付与する。
			 * @param shard 発射対象の破片参照。
			 * @param index 破片インデックス。
			 */
			void LaunchShard(Shard& shard, int index);

			/**
			 * @brief 飛散中の破片1個分の重力落下・回転・明滅・画面外フェードを更新する。
			 * @param shard 更新対象の破片参照。
			 * @param dt    クランプ済み経過時間（秒）。
			 */
			void UpdateShard(Shard& shard, float dt);

			/**
			 * @brief 全破片の初期化と着弾位置への再配置を行う。
			 */
			void ResetShards();

			/**
			 * @brief 飛散中の全破片を更新する。
			 * @param dt クランプ済み経過時間（秒）。
			 */
			void UpdateShards(float dt);

			/**
			 * @brief 黒暗転幕のアルファ値を経過時間から更新する。
			 * @param t 演出開始からの経過秒。
			 */
			void UpdateFade(float t);

			/**
			 * @brief  中央原点の画面座標（上が+Y）をシェーダー用の左上原点UV（0〜1）へ変換する。
			 * @param  screenPos 画面座標（px）。
			 * @return 変換後のUV座標（0〜1）。
			 */
			Vector2 ToUV(const Vector2& screenPos) const;

			/**
			 * @brief  着弾直後の減衰する画面揺れオフセットを計算する。
			 * @param  t 演出開始からの経過秒。
			 * @return 画面揺れオフセット（px）。揺れ終了後はゼロベクトル。
			 */
			Vector2 CalcShakeOffset(float t) const;


		private:
			Sprite crackLayer_;						//!< ヒビ＋フラッシュ用フルスクリーン（専用fx）。
			Sprite fade_;							//!< 最前面の黒暗転幕。
			Shard shards_[kShardCount];				//!< 飛散する鋭利なガラス破片。
			ShatterCB cb_;							//!< fx へ渡す定数。

			Vector2 impactPos_ = Vector2::Zero;		//!< 着弾の画面座標。
			Vector2 shakeOffset_ = Vector2::Zero;	//!< 衝撃の揺れオフセット。
			Vector2 centerPivot_ = { 0.5f, 0.5f };	//!< 中央ピボット。
			float elapsed_ = 0.0f;					//!< 演出開始からの経過秒。
			bool inited_ = false;					//!< Init 済みか。
			bool playing_ = false;					//!< 再生中か。
			bool finished_ = false;					//!< 暗転完了か。
			bool shardsReleased_ = false;			//!< 破片に初速を与え済みか。
		};
	}
}