#pragma once
#include "Src/Scene/IScene.h"
#include "Src/UI/Title/TitleUI.h"
#include "Src/UI/Title/ScreenShatterUI.h"

namespace nsApp
{
	namespace nsUI
	{
		class TitleStage;
	}

	namespace nsScene
	{
		/**
		 * @file   TitleMenuSceneBase.h
		 * @brief  TitleScene と MenuScene の共通骨格（Template Method）。
		 * @details 画面割れ演出・先行ロード・共通メニューコマンド・デバッグ遷移をここに集約する。
		 *          派生は OnInitScene / OnPreMenuUpdate / OnCustomMenuCommand だけ差分を書く。
		 *          MenuScene は廃止せず、Option 戻り用の受け口として残す。
		 * @author Yamaguchi Hayato
		 * @date   2026/12/09: 新規作成日。
		 */
		class TitleMenuSceneBase : public IScene
		{
		public:
			/* コンストラクタとデストラクタ。*/
			TitleMenuSceneBase() = default;
			virtual ~TitleMenuSceneBase();


		public:
			/* ライフサイクル（骨格は固定。差分は protected フックへ）。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;


		protected:
			/**
			 * @brief 派生ごとの初期化（UI と立ち絵の用意）。
			 * @details Start() の先頭で必ず呼ばれる。
			 */
			virtual void OnInitScene() = 0;

			/**
			 * @brief メニューコマンド実行の前処理。
			 * @return true ならそのフレームのメニューコマンド実行を止める（デモ動画中など）。
			 */
			virtual bool OnPreMenuUpdate()
			{
				return false;
			}

			/**
			 * @brief 基底で扱わない派生固有コマンド。
			 * @param enCommand 決まった行き先。
			 * @details 例: TitleScene の PlayDemo。
			 */
			virtual void OnCustomMenuCommand(nsUI::EnTitleCommand enCommand)
			{
				(void)enCommand;
			}

			/**
			 * @brief START 選択時の画面割れ演出と、裏での先行アセット読み込みを開始する。
			 */
			void BeginStartSequence();

			/**
			 * @brief メニューで決まった行き先を実行する。
			 * @param enCommand 決まった行き先。
			 * @details switch は使わず if 早帰りで分岐する。
			 */
			void ApplyMenuCommand(nsUI::EnTitleCommand enCommand);


		protected:
			nsUI::TitleUI* pMenuUI_ = nullptr;			//! 所有するタイトル／メニュー UI。
			nsUI::TitleStage* pTitleStage_ = nullptr;	//! 共有の立ち絵。デストラクタでは破棄しない。
			nsUI::ScreenShatterUI screenShatter_;		//! START 後の画面割れ。
			bool bWaitingShatter_ = false;				//! 画面割れ演出の完了待ち。
		};
	}
}
