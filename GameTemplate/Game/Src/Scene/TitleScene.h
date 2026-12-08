#pragma once
/**
 * @file   TitleScene.h
 * @brief  タイトルシーン管理クラス。
 * @author Yamaguchi Hayato
 * @date   2026/08/18
 * @note   PRESS ANY KEY → メニュー操作までこのシーンで完結する。
 *         シーン切替を挟むと入場直後に入力が空くため、MenuScene へは渡さない。
 */

#include "Src/Scene/IScene.h"
#include "Src/UI/Title/TitleUI.h"
#include "Src/UI/Title/ScreenShatterUI.h"

namespace nsApp
{
	namespace nsUI {
		class VideoScreen;
		class TitleStage;
	}

	namespace nsScene
	{
		class TitleScene : public IScene
		{
		public:
			/* コンストラクタとデストラクタ。*/
			TitleScene() = default;
			virtual ~TitleScene();


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;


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

			/**
			 * @brief タイトルの表示を生成する。
			 */
			void CreateTitle();

			/**
			 * @brief タイトルで決まった行き先を実行する。
			 * @param enCommand 決まった行き先。
			 */
			void ApplyTitleCommand(nsUI::EnTitleCommand enCommand);

			/**
			 * @brief START 選択時の画面割れ演出と、裏での先行アセット読み込みを開始する。
			 */
			void BeginStartSequence();


		private:
			nsUI::TitleUI* pTitleUI_ = nullptr; //! タイトル本体。
			nsUI::TitleStage* pTitleStage_ = nullptr; //! 立ち絵。破棄時は触らない（共有）。
			nsUI::VideoScreen* pVideoScreen_ = nullptr; //! 動画の再生画面。タイトルでしばらく操作が無いときだけ作る。
			nsUI::ScreenShatterUI screenShatter_; //! START後の画面割れ。
			bool waitingShatter_ = false; //! 演出待ち中か。
		};
	}
}
