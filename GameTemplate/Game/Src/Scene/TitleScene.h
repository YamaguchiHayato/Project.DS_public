#pragma once
#include "Src/Scene/Menu/TitleMenuSceneBase.h"

namespace nsApp
{
	namespace nsUI
	{
		class VideoScreen;
	}

	namespace nsScene
	{
		/**
		 * @file   TitleScene.h
		 * @brief  タイトルシーン管理クラス。
		 * @details PRESS ANY KEY → メニュー操作までこのシーンで完結する。
		 *          シーン切替を挟むと入場直後に入力が空くため、MenuScene へは渡さない。
		 *          共通の画面割れ・コマンドは TitleMenuSceneBase へ寄せ、ここではデモ動画だけ持つ。
		 * @author Yamaguchi Hayato
		 * @date   2026/08/18
		 * @date   2026/12/09: TitleMenuSceneBase 継承へ変更し、デモ動画だけにスリム化。
		 */
		class TitleScene : public TitleMenuSceneBase
		{
		public:
			/* コンストラクタとデストラクタ。*/
			TitleScene() = default;
			virtual ~TitleScene();


		protected:
			/**
			 * @brief タイトル UI と立ち絵を用意する（PRESS ANY KEY から）。
			 */
			void OnInitScene() override;

			/**
			 * @brief デモ動画再生中はメニュー入力を止める。
			 * @return 動画再生中なら true。
			 */
			bool OnPreMenuUpdate() override;

			/**
			 * @brief 基底で扱わないコマンド（PlayDemo）を処理する。
			 * @param enCommand 決まった行き先。
			 */
			void OnCustomMenuCommand(nsUI::EnTitleCommand enCommand) override;


		private:
			/**
			 * @brief 動画の再生中の更新。何かキーを押すか再生が終わったら、タイトルへ戻る。
			 * @return 動画の再生中なら true。
			 */
			bool UpdateVideo();

			/**
			 * @brief タイトルを隠して動画を流し始める。
			 */
			void StartDemoVideo();

			/**
			 * @brief 動画を止めて、PRESS ANY KEY の画面へ戻す。
			 */
			void StopDemoVideo();


		private:
			nsUI::VideoScreen* pVideoScreen_ = nullptr; //! 動画の再生画面。タイトルでしばらく操作が無いときだけ作る。
		};
	}
}
