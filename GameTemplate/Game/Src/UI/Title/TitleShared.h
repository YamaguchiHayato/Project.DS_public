#pragma once
/**
 * @file   TitleShared.h
 * @brief  タイトル／メニュー／オプションで共有する定数とヘルパー。
 * @details 状態（メンバや static）は持たない。GO名・優先度・URL・着弾座標と、
 *          TitleStage の取得／破棄、リポジトリを開く処理だけをまとめる。
 *          ShaderPreload / Title / Menu / Option が同じ文字列を直書きしないための集約点。
 * @author Yamaguchi Hayato
 * @date   2026/12/09: 新規作成日。
 */

#include "Src/UI/Title/TitleStage.h"

namespace nsApp
{
	namespace nsUI
	{
		namespace nsTitleShared
		{
			/*--------------------------------------------------------------------------*/
			/* ゲームオブジェクト優先度                                                   */
			/*--------------------------------------------------------------------------*/
			constexpr int GO_PRIORITY_TITLE_UI = 0;		//! タイトル／メニュー UI の優先度。
			constexpr int GO_PRIORITY_OPTION_UI = 0;	//! オプション UI の優先度。
			constexpr int GO_PRIORITY_VIDEO_SCREEN = 0;	//! デモ動画画面の優先度。
			constexpr int GO_PRIORITY_TITLE_STAGE = 1;	//! 立ち絵（TitleStage）の優先度。UI より後に更新する。
			constexpr int GO_PRIORITY_DIFFICULTY_UI = 0;//! 難易度選択 UI の優先度。

			/*--------------------------------------------------------------------------*/
			/* ゲームオブジェクト名                                                       */
			/*--------------------------------------------------------------------------*/
			constexpr const char* GO_NAME_TITLE_UI = "title";			//! タイトル／メニュー UI の名前（TitleScene 側）。
			constexpr const char* GO_NAME_MENU_UI = "menu";				//! メニュー UI の名前（MenuScene 新規生成時）。
			constexpr const char* GO_NAME_OPTION_UI = "option";			//! オプション UI の名前。
			constexpr const char* GO_NAME_VIDEO_SCREEN = "videoScreen";	//! デモ動画の名前。
			constexpr const char* GO_NAME_TITLE_STAGE = "titleStage";	//! 立ち絵ステージの名前。
			constexpr const char* GO_NAME_DIFFICULTY_UI = "difficulty";	//! 難易度選択 UI の名前。

			/*--------------------------------------------------------------------------*/
			/* 外部リンク・START 演出                                                      */
			/*--------------------------------------------------------------------------*/
			constexpr const wchar_t* REPOSITORY_URL = L"https://github.com/YamaguchiHayato/Project.DS";	//! GitHub リポジトリ URL。
			constexpr const wchar_t* SHELL_VERB_OPEN = L"open";	//! ShellExecuteW でブラウザを開くときの操作指定。
			constexpr float START_IMPACT_POS_X = -450.0f;		//! START 行付近の着弾位置 X（画面割れ演出）。
			constexpr float START_IMPACT_POS_Y = -146.0f;		//! START 行付近の着弾位置 Y（画面割れ演出）。

			/**
			 * @brief 共有の立ち絵を探す。無ければ生成して返す。
			 * @return TitleStage のポインタ。
			 * @details ShaderPreload / Title / Menu / Option で同じインスタンスを使い回す。
			 */
			inline TitleStage* FindOrCreateTitleStage()
			{
				/* 既存があればそれを返す（共有寿命）。*/
				TitleStage* pStage = FindGO<TitleStage>(GO_NAME_TITLE_STAGE);
				if (pStage != nullptr)
					return pStage;

				/* 無ければ生成する。優先度は UI より後ろ。*/
				return NewGO<TitleStage>(GO_PRIORITY_TITLE_STAGE, GO_NAME_TITLE_STAGE);
			}

			/**
			 * @brief 立ち絵を破棄する（START 決定時の画面割れ直前専用）。
			 * @param pStage 所有ポインタ参照。破棄後は nullptr になる。
			 * @details pStage が null でも FindGO で残っていないか確認し、取りこぼしを防ぐ。
			 *          Title / Option のデストラクタでは呼ばないこと（共有寿命のため）。
			 */
			inline void DestroyTitleStage(TitleStage*& pStage)
			{
				/* 呼び出し側が握っているポインタを先に消す。*/
				if (pStage != nullptr)
				{
					DeleteGO(pStage);
					pStage = nullptr;
				}

				/* 名前で残っていないか念のため確認する（取りこぼし防止）。*/
				TitleStage* pFound = FindGO<TitleStage>(GO_NAME_TITLE_STAGE);
				if (pFound != nullptr)
					DeleteGO(pFound);
			}

			/**
			 * @brief 規定ブラウザで GitHub リポジトリを開く。
			 * @details 呼び出し側 .cpp で Shell32.lib をリンクすること。
			 */
			inline void OpenRepositoryPage()
			{
				ShellExecuteW(nullptr, SHELL_VERB_OPEN, REPOSITORY_URL, nullptr, nullptr, SW_SHOWNORMAL);
			}
		}
	}
}
