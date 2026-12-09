#pragma once
#include "Src/Scene/IScene.h"
#include "Src/UI/Loading/LoadingCircleSweep.h"

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @file   LoadingScene.h
		 * @brief  本編へ入る前のローディング画面。見た目の演出と InGameLoader の進行待ちを担う。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/12: 新規作成日。
		 * @date   2026/11/16: 銃＋円の光＋読＋数値バーの演出に差し替え。
		 * @date   2026/11/17: InGameLoader の進捗を見積もるように変更。
		 * @date   2026/12/05: 先行ロードの引き継ぎと、開始時・完了時の暗転フェードを追加。
		 * @date   2026/12/09: ポーズからタイトルへ戻る用モード（読み込みなし）を追加。
		 */
		class LoadingScene : public IScene
		{
		public:
			/* コンストラクタとデストラクタ。*/
			LoadingScene() = default;
			virtual ~LoadingScene() = default;


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;


		private:
			/**
			 * @brief 暗い幕を用意する。
			 */
			void InitBackdrop();

			/**
			 * @brief 銃と穴の円・読を用意する。
			 */
			void InitGunMotif();

			/**
			 * @brief 進捗バーと数値を用意する。
			 */
			void InitProgressBar();

			/**
			 * @brief 開始時のフェードインと完了時のフェードアウトに使う黒幕を用意する。
			 */
			void InitFadeCurtain();

			/**
			 * @brief 表示用の進捗を実進捗へ寄せ、見た目を更新する。
			 * @param dt 経過時間(秒)。
			 */
			void UpdateDisplayProgress(float dt);

			/**
			 * @brief 一定周期で画像に光を移動させる更新処理。
			 * @param dt 経過時間(秒)。
			 */
			void UpdateSweepEffect(float dt);

			/**
			 * @brief 開始時の暗転明けと、100%到達後の暗転フェードを更新する。
			 */
			void UpdateFadeCurtain();

			/**
			 * @brief バーと数値だけを進捗に合わせる。円と読は触らない。
			 * @param progress 0〜1。
			 */
			void ApplyProgressVisual(float progress);

			/**
			 * @brief 必須読み込みが終わり、最短表示時間と暗転を過ぎたら InGame へ進む。
			 */
			void TryFinishLoading();

			/**
			 * @brief 銃の穴の中心座標を返す。
			 */
			Vector3 GetHolePosition() const;


		private:
			nsUI::LoadingCircleSweep sweepLight_;			//! 縦長の半楕円ライト。円画像の左半分だけ使う。
			SpriteRender backdrop_;							//! 画面全体を覆う暗い幕。
			SpriteRender gun_;								//! 穴あきの銃。
			SpriteRender circleFill_;						//! 穴を埋めて光る円。
			SpriteRender glowInner_;						//! 円の内側のにじみ。
			SpriteRender glowOuter_;						//! 円の外側の光。
			SpriteRender barBack_;							//! 進捗バーの背景。
			SpriteRender barFill_;							//! 進捗バーの塗り。
			SpriteRender fadeCurtain_;						//! 開始時フェードイン・完了時フェードアウト用の黒幕。
			FontRender kanji_;								//! 穴の中の「読」。
			FontRender percentText_;						//! 進捗の数値。
			float displayProgress_ = 0.0f;					//! 見た目に使う進捗(0〜1)。実進捗へ追従する。
			float elapsed_ = 0.0f;							//! 画面が出てからの秒数。
			float fadeElapsed_ = 0.0f;						//! 完了フェード開始からの秒数。
			float fadeAlpha_ = 1.0f;						//! 黒幕の現在の不透明度(0〜1)。
			bool isFadingOut_ = false;						//! 100%到達後の暗転フェード中か。
			bool isFinished_ = false;						//! 次シーンへの切替を予約済みか。
			bool isRevealStarted_ = false;					//! 黒待ちを終え、フェードインを開始したか。
			bool bReturnToTitle_ = false;					//! ポーズからのタイトル戻りか（InGameLoader を使わない）。
		};
	}
}