#pragma once
#include "Src/Scene/IScene.h"

namespace nsApp
{
	namespace nsUI
	{
		class ShaderPreloadUI;
	}

	namespace nsScene
	{
		/**
		 * @file    ShaderPreloadScene.h
		 * @brief   起動時シェーダー事前コンパイル専用シーン。
		 * @details 演出本体は ShaderPreloadUI に任せ、完了後に Logo へ進む。
		 *          BootLogoScene と同じく、シーンは NewGO と遷移だけを担う。
		 * @author  Yamaguchi Hayato
		 * @date    2026/12/04: 新規作成日。
		 */
		class ShaderPreloadScene : public IScene
		{
		public:
			/* コンストラクタとデストラクタ。*/
			ShaderPreloadScene() = default;
			virtual ~ShaderPreloadScene();


		public:
			/**
			 * @brief  ShaderPreloadUI を生成する。
			 * @return 成功なら true。
			 */
			bool Start() override;

			/**
			 * @brief UI 完了を待ち、Logo へ遷移する。スキップはしない。
			 */
			void Update() override;

			/**
			 * @brief 描画は UI 側に任せるため空実装。
			 * @param rc 未使用。
			 */
			void Render(RenderContext& rc) override {}


		private:
			nsUI::ShaderPreloadUI* pPreloadUI_ = nullptr;	//!< 事前コンパイル案内UI。
		};
	}
}