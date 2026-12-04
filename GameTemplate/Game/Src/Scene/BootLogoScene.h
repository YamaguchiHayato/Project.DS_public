#pragma once
#include "Src/Scene/IScene.h"

namespace nsApp
{
	namespace nsUI
	{
		class TeamLogoUI;
	}

	namespace nsScene
	{
		/**
		 * @file    BootLogoScene.h
		 * @brief   起動ロゴシーン。演出本体は TeamLogoUI に任せ、終わったら Title へ進む。
		 * @details TitleScene が TitleUI を NewGO するのと同じ型。
		 * @author  Yamaguchi Hayato
		 * @date    2026/12/04: 新規作成日。
		 */
		class BootLogoScene : public IScene
		{
		public:
			/* コンストラクタとデストラクタ。*/
			BootLogoScene() = default;
			virtual ~BootLogoScene();


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override {}


		private:
			nsUI::TeamLogoUI* pLogoUI_ = nullptr;	//! ロゴ演出。Start で生成。
		};
	}
}