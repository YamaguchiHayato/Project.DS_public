#include "stdafx.h"
#include "ShaderPreloadUI.h"
#include "src/UI/InGame/UIBase.h"
#include <algorithm>
#include <cstdio>

namespace
{
	/*--------------------------------------------------------------------------*/
	/* 画面・テクスチャ                                                         */
	/*--------------------------------------------------------------------------*/
	const float SCREEN_W = 1920.0f;							//!< 基準スクリーン幅（px）。
	const float SCREEN_H = 1080.0f;							//!< 基準スクリーン高さ（px）。
	const float MAX_DELTA_TIME = 0.05f;						//!< コンパイル直後のスパイクで演出が飛ぶのを防ぐデルタタイム上限（秒）。
	const char* PATH_WHITE = "Assets/sprite/white.dds";		//!< 単色矩形用テクスチャ。

	/*--------------------------------------------------------------------------*/
	/* レイアウト。  */
	/*--------------------------------------------------------------------------*/
	const float BAR_W = 740.0f;								//!< メーター横幅（文章ブロック幅と統一）。
	const float BAR_H = 6.0f;								//!< メーター高さ（スリムな細バー）。
	const float BAR_Y = -65.0f;								//!< メーター中心Y座標。
	const float BLOCK_LEFT_X = -BAR_W * 0.5f;				//!< 文章ブロック＆バーの共通左端X座標（-370px）。
	const float BLOCK_RIGHT_X = BAR_W * 0.5f;				//!< バーの右端X座標（+370px）。

	const float TEXT_SCALE = 0.66f;							//!< 3行共通の控えめなフォントスケール。
	const float PERCENT_SCALE = 0.62f;						//!< 右端パーセント表示のフォントスケール。
	const float LINE1_Y = 58.0f;							//!< 1行目のY座標。
	const float LINE2_Y = 22.0f;							//!< 2行目のY座標（行間 36px）。
	const float LINE3_Y = -14.0f;							//!< 3行目のY座標（行間 36px）。
	const float PERCENT_Y = BAR_Y - 14.0f;					//!< 進捗パーセント表示のY座標（バーのすぐ下）。

	const Vector2 PIVOT_CENTER = { 0.5f, 0.5f };			//!< 中央ピボット。
	const Vector2 PIVOT_LEFT = { 0.0f, 0.5f };				//!< 左中央ピボット（横スケール用）。

	/*--------------------------------------------------------------------------*/
	/* カラー（ロゴ・タイトルの世界観に馴染む落ち着いたトーン）                 */
	/*--------------------------------------------------------------------------*/
	const Vector4 BG_COLOR = { 0.02f, 0.01f, 0.03f, 1.0f };			//!< TeamLogoUI と共通のダーク背景。
	const Vector4 BAR_BACK_COLOR = { 0.16f, 0.14f, 0.20f, 0.95f };	//!< メーター背景の暗色グレー。
	const Vector4 BAR_FILL_COLOR = { 0.72f, 0.48f, 0.92f, 1.0f };	//!< ロゴと統一感を持たせた淡いネオンパープル。
	const Vector4 TEXT_BASE_COLOR = { 0.84f, 0.82f, 0.89f, 1.0f };	//!< 落ち着いたシルバーパープル文字色。
	const Vector4 SUB_TEXT_COLOR = { 0.66f, 0.64f, 0.72f, 1.0f };	//!< 注意書き・％表示用の少し抑えた文字色。

	/*--------------------------------------------------------------------------*/
	/* 進行制御                                                                 */
	/*--------------------------------------------------------------------------*/
	const float MIN_DISPLAY_SEC = 1.4f;						//!< 一瞬で終わっても文章が読める最低表示時間（秒）。
	const float FADE_OUT_SEC = 0.35f;						//!< ロゴへ渡す前の暗転時間（秒）。
	const float FOLLOW_SPEED = 10.0f;						//!< 表示進捗が実進捗へ寄る速さ。

	const Vector3 ORIGIN = Vector3::Zero;					//!< 原点。
	const Vector3 SCALE_ONE = Vector3::One;					//!< 等倍スケール。

	/**
	 * @brief  値を 0.0〜1.0 に収める。
	 * @param  value 入力値。
	 * @return クランプ後の値。
	 */
	float Clamp01(float value)
	{
		return (std::max)(0.0f, (std::min)(1.0f, value));
	}

	/**
	 * @brief FontRender に指定の RGB とフェード倍率を反映した色を設定する。
	 * @param font      対象フォント。
	 * @param baseColor 基準カラー。
	 * @param alphaMul  フェードアウト用の不透明度倍率（0.0〜1.0）。
	 */
	void ApplyTextColorWithFade(FontRender& font, const Vector4& baseColor, float alphaMul)
	{
		font.SetColor({ baseColor.x, baseColor.y, baseColor.z, baseColor.w * Clamp01(alphaMul) });
	}
}


namespace nsApp
{
	namespace nsUI
	{
		bool ShaderPreloadUI::Start()
		{
			/* Runner を初期化してタスク表を読み込む。*/
			runner_.Reset();
			BuildLayers();
			ApplyBarVisual(0.0f);
			return true;
		}


		void ShaderPreloadUI::BuildLayers()
		{
			/* Canvas を生成する。*/
			canvas_ = std::make_unique<UICanvas>();
			canvas_->transform_.localPosition_ = ORIGIN;

			/* 0. 最背面：ダーク背景。*/
			backdrop_ = canvas_->CreateUI<ImageUI>();
			backdrop_->Initialize(PATH_WHITE, SCREEN_W, SCREEN_H, ORIGIN, SCALE_ONE, Quaternion::Identity);
			backdrop_->SetPivot(PIVOT_CENTER);
			backdrop_->SetMulColor(BG_COLOR);

			/* 1. メーター背景（中央ピボット）。*/
			barBack_ = canvas_->CreateUI<ImageUI>();
			barBack_->Initialize(PATH_WHITE, BAR_W, BAR_H, Vector3(0.0f, BAR_Y, 0.0f), SCALE_ONE, Quaternion::Identity);
			barBack_->SetPivot(PIVOT_CENTER);
			barBack_->SetMulColor(BAR_BACK_COLOR);

			/* 2. メーター塗り（左端基準。横スケールだけで進捗を表現する）。*/
			barFill_ = canvas_->CreateUI<ImageUI>();
			barFill_->Initialize(PATH_WHITE, BAR_W, BAR_H, Vector3(BLOCK_LEFT_X, BAR_Y, 0.0f), SCALE_ONE, Quaternion::Identity);
			barFill_->SetPivot(PIVOT_LEFT);
			barFill_->SetMulColor(BAR_FILL_COLOR);
			barFill_->transform_.localScale_ = Vector3(0.0f, 1.0f, 1.0f);

			/* 3. 最前面：終了フェード用黒幕（初期は透明）。*/
			fade_ = canvas_->CreateUI<ImageUI>();
			fade_->Initialize(PATH_WHITE, SCREEN_W, SCREEN_H, ORIGIN, SCALE_ONE, Quaternion::Identity);
			fade_->SetPivot(PIVOT_CENTER);
			fade_->SetMulColor({ 0.0f, 0.0f, 0.0f, 0.0f });

			/* 4. 左揃え案内テキスト3行（左端 BLOCK_LEFT_X を統一してブロック化する）。*/
			line1Text_.SetScale(TEXT_SCALE);
			line1Text_.SetText(L"ゲームの描画を最適化するため、シェーダーの");
			line1Text_.SetPosition({ BLOCK_LEFT_X, LINE1_Y, 0.0f });

			line2Text_.SetScale(TEXT_SCALE);
			line2Text_.SetText(L"準備を行っています");
			line2Text_.SetPosition({ BLOCK_LEFT_X, LINE2_Y, 0.0f });

			line3Text_.SetScale(TEXT_SCALE);
			line3Text_.SetText(L"使用環境によって処理に時間がかかる場合があります");
			line3Text_.SetPosition({ BLOCK_LEFT_X, LINE3_Y, 0.0f });

			percentText_.SetScale(PERCENT_SCALE);

			UpdateFade();
			canvas_->Update();
		}


		void ShaderPreloadUI::ApplyBarVisual(float progress)
		{
			/* バー塗りレイヤーの横スケールを進捗に合わせる。*/
			const float p = Clamp01(progress);
			barFill_->transform_.localScale_ = Vector3(p, 1.0f, 1.0f);

			/* パーセント表示は整数値が変わったときだけテキストを更新してバー右下に揃える。*/
			const int percent = static_cast<int>(p * 100.0f + 0.5f);
			if (percent != lastDisplayedPercent_)
			{
				/* 前回表示パーセント値を更新して文字列を生成する。*/
				lastDisplayedPercent_ = percent;
				wchar_t buf[16] = {};
				swprintf_s(buf, L"%d%%", percent);
				percentText_.SetText(buf);

				/* 文字列の幅を測定して右端に揃える。*/
				const Vector2 size = percentText_.MeasureText();
				percentText_.SetPosition({ BLOCK_RIGHT_X - size.x, PERCENT_Y, 0.0f });
			}
		}


		void ShaderPreloadUI::UpdateDisplayProgress(float dt)
		{
			/* Runner の実進捗へ displayProgress_ を滑らかに寄せる。*/
			const float target = runner_.GetProgress();
			displayProgress_ += (target - displayProgress_) * Clamp01(FOLLOW_SPEED * dt);

			/* Runner が完了している場合は、displayProgress_ を 0.99f 以上にする。*/
			if (runner_.IsDone())
				displayProgress_ = (std::max)(displayProgress_, 0.99f);

			/* バー塗りレイヤーの横スケールとパーセント文字列を進捗に合わせる。*/
			ApplyBarVisual(displayProgress_);
		}


		void ShaderPreloadUI::UpdateFade()
		{
			/* フェードアウト中は黒幕アルファを増やし、テキストのアルファを減らす。*/
			if (fadingOut_)
				alpha_ = Clamp01(fadeOutElapsed_ / FADE_OUT_SEC);

			/* 黒幕のアルファを反映する。*/
			fade_->SetMulColor({ 0.0f, 0.0f, 0.0f, alpha_ });

			/* FontRender は canvas_ の外で描画されるため、黒幕と逆のアルファを掛けて一緒に消す。*/
			const float textAlpha = 1.0f - alpha_;
			ApplyTextColorWithFade(line1Text_, TEXT_BASE_COLOR, textAlpha);
			ApplyTextColorWithFade(line2Text_, TEXT_BASE_COLOR, textAlpha);
			ApplyTextColorWithFade(line3Text_, SUB_TEXT_COLOR, textAlpha);
			ApplyTextColorWithFade(percentText_, SUB_TEXT_COLOR, textAlpha);
		}


		void ShaderPreloadUI::TryFinish()
		{
			/* 全タスク完了かつ最低表示時間経過後にフェードを開始し、完了時に finished_ を立てる。*/
			if (finished_ || !runner_.IsDone() || elapsed_ < MIN_DISPLAY_SEC)
				return;

			/* フェードアウト開始。displayProgress_ を 1.0f にしてバーを満タンにする。*/
			if (!fadingOut_)
			{
				fadingOut_ = true;
				displayProgress_ = 1.0f;
				ApplyBarVisual(1.0f);
				return;
			}

			/* フェードアウト中は経過時間を加算し、FADE_OUT_SEC 経過後に finished_ を立てる。*/
			if (fadeOutElapsed_ >= FADE_OUT_SEC)
				finished_ = true;
		}


		void ShaderPreloadUI::Update()
		{
			/* すべてのタスク完了かつ最低表示時間経過後にフェードを開始し、完了時に finished_ を立てる。*/
			if (finished_)
				return;

			/* コンパイル直後の長いフレームでもバーや最低表示時間が飛ばないよう dt を制限する。*/
			const float dt = (std::min)(g_gameTime->GetFrameDeltaTime(), MAX_DELTA_TIME);
			elapsed_ += dt;

			/* Runner が未完了ならタイムバジェット内でタスクを進める（最低1件は必ず実行する）。*/
			if (!runner_.IsDone())
				runner_.Step();

			/* フェードアウト中は経過時間を加算する。*/
			if (fadingOut_)
				fadeOutElapsed_ += dt;

			/* Runner の実進捗へ displayProgress_ を滑らかに寄せ、バーとパーセント表示へ反映する。*/
			UpdateDisplayProgress(dt);
			UpdateFade();
			TryFinish();
			canvas_->Update();
		}


		void ShaderPreloadUI::Render(RenderContext& rc)
		{
			/* Canvas は最背面の背景から最前面の黒幕まで描画する。*/
			if (canvas_ != nullptr)
				canvas_->Render(rc);

			/* Canvas の外で描画される FontRender は黒幕のフェードアルファを掛けて一緒に消す。*/
			line1Text_.Draw(rc);
			line2Text_.Draw(rc);
			line3Text_.Draw(rc);
			percentText_.Draw(rc);
		}
	}
}