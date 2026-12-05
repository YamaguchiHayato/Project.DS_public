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
		 * @file   MenuScene.h
		 * @brief  メニューシーン。START / OPTION / GITHUB / END を扱う。
		 * @details START 決定後は ScreenShatterUI を再生し、完了後に Loading へ進む。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/03: 新規作成日。
		 * @date   2026/11/03: スタート後の演出を再生する窓口を追加。
		 * @date   2026/12/05: マジックナンバー定数化、安全破棄とゲーム開始処理の関数切り出し。
		 */
		class MenuScene : public IScene
		{
		public:
			/* コンストラクタとデストラクタ。*/
			MenuScene() = default;
			virtual ~MenuScene();


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;


		private:
			/**
			 * @brief メニューで決まった行き先を実行する。
			 * @param enCommand 決まった行き先。
			 */
			void ApplyMenuCommand(nsUI::EnTitleCommand enCommand);

			/**
			 * @brief START 選択時の画面割れ演出と、裏での先行アセット読み込みを開始する。
			 */
			void BeginStartSequence();


		private:
			nsUI::TitleUI* pMenuUI_ = nullptr;			//!< メニューUI。
			nsUI::TitleStage* pTitleStage_ = nullptr;	//!< 背景モデル。
			nsUI::ScreenShatterUI screenShatter_;		//!< START後の銃撃＆画面割れ。
			bool waitingShatter_ = false;				//!< 演出待ち中か。
		};
	}
}