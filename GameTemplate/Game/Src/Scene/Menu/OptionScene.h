#pragma once
#include "Src/Scene/IScene.h"

namespace nsApp
{
	namespace nsUI
	{
		class OptionUI;
		class TitleStage;
	}

	namespace nsScene
	{
		/**
		 * @file   OptionScene.h
		 * @brief  設定シーン（単独入場・旧経路用）。通常の Title/Menu はオーバーレイで開く。
		 * @details オプション中は TitleStage を非表示にする。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/04: 背景に TitleStage を残すようにした。
		 * @date   2026/12/09: オプション中は立ち絵を隠す。Title/Menu はオーバーレイ優先。
		 */
		class OptionScene : public IScene
		{
		public:
			/* コンストラクタとデストラクタ。*/
			OptionScene() = default;
			virtual ~OptionScene();


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override {}


		private:
			nsUI::OptionUI* pOptionUI_ = nullptr; //! 設定の表示。
			nsUI::TitleStage* pTitleStage_ = nullptr; //! タイトルの立ち絵。オプション中は非表示。
		};
	}
}