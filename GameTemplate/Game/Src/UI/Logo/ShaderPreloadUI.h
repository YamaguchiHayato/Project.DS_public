
#pragma once
#include <memory>
#include "src/UI/InGame/UIBase.h"
#include "Src/System/ShaderCompile/ShaderCompileRunner.h"

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @file    ShaderPreloadUI.h
		 * @brief   起動ロゴ前のシェーダー事前コンパイル案内UIの宣言。
		 * @details 左揃えテキストブロック＋同幅スリムバー＋進捗パーセント表示でコンシューマ風の見た目を提供する。
		 *          実コンパイルは nsSystem::nsShaderCompile::ShaderCompileRunner に委譲する。
		 * @author  Yamaguchi Hayato
		 * @date    2026/12/04: 新規作成日。
		 */
		class ShaderPreloadUI : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			ShaderPreloadUI() = default;
			virtual ~ShaderPreloadUI() = default;


		public:
			/**
			 * @brief  レイヤー構築と Runner の初期化を行う。
			 * @return 初期化成功なら true。
			 */
			bool Start() override;

			/**
			 * @brief 1フレーム分のコンパイル進行・表示追従・フェードアウトを更新する。
			 */
			void Update() override;

			/**
			 * @brief キャンバスと案内テキストを描画する。
			 * @param rc レンダーコンテキスト。
			 */
			void Render(RenderContext& rc) override;


		public:
			/**
			 * @brief  事前ロードとフェードアウトがすべて終わったかを取得する。
			 * @return 次フェーズ（TeamLogoUI）へ進んでよければ true。
			 */
			inline bool IsFinished() const
			{
				return finished_;
			}


		private:
			/**
			 * @brief 背景・メーター・フェード幕・左揃え案内テキストを組み立てる。
			 */
			void BuildLayers();

			/**
			 * @brief Runner の実進捗へ displayProgress_ を滑らかに寄せ、バーとパーセント表示へ反映する。
			 * @param dt クランプ済みのフレーム経過時間（秒）。
			 */
			void UpdateDisplayProgress(float dt);

			/**
			 * @brief バー塗りレイヤーの横スケールとパーセント文字列を進捗に合わせる。
			 * @param progress 0.0〜1.0 の表示用進捗。
			 */
			void ApplyBarVisual(float progress);

			/**
			 * @brief 終了フェード中の黒幕アルファおよびテキストのフェードアルファを更新する。
			 */
			void UpdateFade();

			/**
			 * @brief 全タスク完了かつ最低表示時間経過後にフェードを開始し、完了時に finished_ を立てる。
			 */
			void TryFinish();


		private:
			std::unique_ptr<UICanvas> canvas_;	//!< 背景・バー・フェード用の親キャンバス。
			ImageUI* backdrop_ = nullptr;		//!< 全画面ダーク背景。
			ImageUI* barBack_ = nullptr;		//!< ロードメーターの背景。
			ImageUI* barFill_ = nullptr;		//!< ロードメーターの塗り（左原点で横スケール）。
			ImageUI* fade_ = nullptr;			//!< 終了時の全画面黒フェード。

			FontRender line1Text_;				//!< 案内テキスト1行目。
			FontRender line2Text_;				//!< 案内テキスト2行目。
			FontRender line3Text_;				//!< 案内テキスト3行目（注意書き）。
			FontRender percentText_;			//!< バー右上の進捗パーセント表示（0%〜100%）。

			nsSystem::nsShaderCompile::ShaderCompileRunner runner_;	//!< コンパイル内部処理。

			int lastDisplayedPercent_ = -1;		//!< 文字列再生成を減らすための前回表示パーセント値。
			float displayProgress_ = 0.0f;		//!< メーター表示用の滑らかな進捗（0〜1）。
			float elapsed_ = 0.0f;				//!< 画面表示開始からの経過秒。
			float fadeOutElapsed_ = 0.0f;		//!< フェードアウト開始からの経過秒。
			float alpha_ = 0.0f;				//!< フェードアウト中の黒幕アルファ（0〜1）。
			bool fadingOut_ = false;			//!< 終了フェード中か。
			bool finished_ = false;				//!< 次フェーズへ渡してよいか。
		};
	}
}