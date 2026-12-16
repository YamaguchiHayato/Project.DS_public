#pragma once
#include "Src/Scene/IScene.h"
#include "Src/Scene/Menu/MenuScene.h"
#include "Src/Scene/Menu/OptionScene.h"
#include "Src/Scene/DifficultySelectScene.h"


namespace nsApp
{
	namespace nsUI {
		class DifficultySelectUI;
	}

	namespace nsScene
	{
		/**
		 * @file   DifficultySelectScene.h
		 * @brief  難易度選択シーン。
		 * @autor  YamaguchiHayato
		 * @date   2026/12/11: 新規作成日。
		 */
		class DifficultySelectScene : public IScene
		{
		public:
			/* コンストラクタとデストラクタ。*/
			DifficultySelectScene() = default;
			virtual ~DifficultySelectScene();


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override {}


		private:
			nsUI::DifficultySelectUI* pDifficultyUI_ = nullptr; //! 難易度選択 UI 本体。
		};
	}
}