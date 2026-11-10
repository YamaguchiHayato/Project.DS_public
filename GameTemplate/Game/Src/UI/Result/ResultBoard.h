#pragma once
#include "stdint.h"
#include "Src/Rule/MatchScore.h"

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @file   ResultBoard.h
		 * @brief  リザルト画面の2D表示。本家のラウンド集計のように、暗い板の上へ戦績を1行ずつ数え上げて出す。
		 * @author Izumida Kiryu
		 * @date   2026/11/10
		 * @note   どのシーンへ移るかは決めない。数え上げが終わったかどうかだけを ResultScene に返す。
		 */
		class ResultBoard
		{
		public:
			/* コンストラクタとデストラクタ。*/
			ResultBoard() = default;
			virtual ~ResultBoard() = default;


		public:
			/**
			 * @brief 表示する戦績を受け取り、板と文字を用意する。
			 * @param iKillCount 撃破数。
			 * @param fClearTime かかった時間(秒)。
			 * @param bWon セーフルームへ着いたら true。
			 * @param stScore 戦績から計算したスコアの内訳。
			 */
			void Init(int iKillCount, float fClearTime, bool bWon, const nsRule::MatchScore& stScore);

			/**
			 * @brief 数え上げを進める。
			 * @param fDeltaTime 前のフレームからの経過時間(秒)。
			 */
			void Update(float fDeltaTime);

			/**
			 * @brief 描画する。
			 * @param rc レンダリングコンテキスト。
			 */
			void Draw(RenderContext& rc);

			/**
			 * @brief 数え上げを飛ばして、最後の値をすぐに出す。
			 */
			void SkipTally();

			/**
			 * @brief 数え上げが終わったか。
			 * @return 全ての行とスコアが出そろっていたら true。
			 */
			bool IsTallyFinished() const;


		private:
			/**
			 * @struct ResultRow
			 * @brief  集計の1行。項目名・記録・点の3列からなる。
			 */
			struct ResultRow
			{
				FontRender stLabelFont_;	//! 項目名(左寄せ)。
				FontRender stRecordFont_;	//! 記録(中央の列に右寄せ)。
				FontRender stPointFont_;	//! 点(右端に右寄せ)。
			};

			/**
			 * @enum  EnRow
			 * @brief 集計の行。上から順に数え上げる。
			 */
			enum class EnRow : uint8_t
			{
				Kill,		//! 撃破数。
				Time,		//! かかった時間。
				Clear,		//! セーフルーム到達。
				Num,		//! 行の数。
			};

			static constexpr int iRowNum_ = static_cast<int>(EnRow::Num);	//! 行の数(配列の大きさ)。

			/**
			 * @brief 行の数え上げの進み具合を返す。
			 * @param fStartTime その行を出し始める時刻(秒)。
			 * @param fCountTime 数え上げにかける時間(秒)。
			 * @return 0〜1。まだ出ていなければ負の値。
			 */
			float CalcProgress(float fStartTime, float fCountTime) const;

			/**
			 * @brief 進み具合に合わせて各行の文字を作り直す。
			 */
			void RefreshTexts();

			/**
			 * @brief 文字の右端を指定した位置にそろえる。
			 * @param stFont そろえる文字。
			 * @param fRightX 右端の位置。
			 * @param fTopY 上端の位置。
			 */
			void AlignRight(FontRender& stFont, float fRightX, float fTopY);


		private:
			/* 板。*/
			SpriteRender stBackdropSprite_;		//! 画面全体を覆う暗い幕。
			SpriteRender stPanelSprite_;		//! 集計を載せる板。
			SpriteRender stHeaderBandSprite_;	//! 見出しの帯。勝ちなら緑、負けなら赤。
			SpriteRender stDividerSprite_;		//! 合計の上に引く線。

			/* 文字。*/
			FontRender stHeadlineFont_;			//! 見出し(SAFE ROOM REACHED / YOU DIED)。
			FontRender stSubHeadlineFont_;		//! 見出しの右に添える小さな文字。
			FontRender stRecordColumnFont_;		//! 列の見出し(RECORD)。
			FontRender stPointColumnFont_;		//! 列の見出し(POINTS)。
			ResultRow stRows_[iRowNum_];		//! 集計の各行。EnRow の順。
			FontRender stScoreLabelFont_;		//! 合計の項目名。
			FontRender stScoreValueFont_;		//! 合計の点。
			FontRender stGuideFont_;			//! 操作ガイド。

			/* 表示する戦績。*/
			int iKillCount_ = 0;				//! 撃破数。
			float fClearTime_ = 0.0f;			//! かかった時間(秒)。
			bool bWon_ = false;					//! セーフルームへ着いたか。
			nsRule::MatchScore stScore_;		//! スコアの内訳。

			float fElapsedTime_ = 0.0f;			//! 表示を始めてからの時間(秒)。数え上げの進み具合はここから決める。
		};
	}
}
