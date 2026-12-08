#pragma once
#include "Src/Scene/Menu/TitleMenuSceneBase.h"

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @file   MenuScene.h
		 * @brief  メニューシーン。START / OPTION / GITHUB / END を扱う。
		 * @details Option 戻りなど EnSceneID::Menu の受け口。共通処理は TitleMenuSceneBase へ寄せ、
		 *          ここでは UI の引き継ぎ／新規生成と立ち絵表示だけを行う。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/03: 新規作成日。
		 * @date   2026/11/03: スタート後の演出を再生する窓口を追加。
		 * @date   2026/12/05: マジックナンバー定数化、安全破棄とゲーム開始処理の関数切り出し。
		 * @date   2026/12/09: TitleMenuSceneBase 継承へ変更し、初期化だけにスリム化。
		 */
		class MenuScene : public TitleMenuSceneBase
		{
		public:
			/* コンストラクタとデストラクタ。*/
			MenuScene() = default;
			virtual ~MenuScene() = default;


		protected:
			/**
			 * @brief メニュー UI の引き継ぎ／新規生成と、立ち絵の表示。
			 * @details TitleScene から渡された TitleUI を優先し、無いとき（Option 戻りなど）だけ新規生成する。
			 */
			void OnInitScene() override;
		};
	}
}
