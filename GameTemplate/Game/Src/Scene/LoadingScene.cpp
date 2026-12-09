#include "stdafx.h"
#include "LoadingScene.h"
#include <algorithm>
#include "Src/Scene/GameFlow.h"
#include "Src/System/JobSystem/JobQueue.h"
#include "Src/System/LoadingLog.h"
#include "Src/System/GamePause.h"
#include "Src/Build/InGameLoader.h"
#include "Src/Actor/Stage/Stage.h"


namespace
{
	/* UIのパス。*/
	const char* BACKDROP_SPRITE_PATH = "Assets/sprite/white.dds";			//! 幕やバーに使う白い画像(色を掛けて使う)。
	const char* GUN_PATH = "Assets/image/loading.DDS";						//! 穴あきの銃。
	const char* CIRCLE_FILL_PATH = "Assets/image/circle_fill.DDS";			//! 穴を埋める円。
	const char* GLOW_INNER_PATH = "Assets/image/glow_ring_inner.DDS";		//! 円の内側の光。
	const char* GLOW_OUTER_PATH = "Assets/image/glow_ring_outer.DDS";		//! 円の外側の光。

	/* 画面中央が原点で、上が +Y。*/
	const float SCREEN_WIDTH = 1920.0f;										//! 幕の幅(画面いっぱい)。
	const float SCREEN_HEIGHT = 1080.0f;									//! 幕の高さ。
	const float MAX_DELTA_TIME = 0.05f;										//! 重いフレーム直後にメーターがワープするのを防ぐ上限(秒)。

	/* 銃を先に定義してから、バー右端を決める。*/
	const float GUN_SIZE = 280.0f;											//! 銃の一辺(正方形表示。loading.png は 736x736)。
	const float GUN_WIDTH = GUN_SIZE;										//! 銃の表示幅。
	const float GUN_HEIGHT = GUN_SIZE;										//! 銃の表示高さ。
	const float GUN_ANGLE_DEG = 50.0f;										//! 銃の傾き(度)。
	const float GUN_VISUAL_HALF = 130.0f;									//! 傾いた銃の左端の目安。
	const Vector3 GUN_POS = { 820.0f, -300.0f, 0.0f };						//! 銃の中心。

	/* バー右端を銃のすぐ左までに伸ばす。*/
	const float BAR_Y = -380.0f;											//! バーの中心の Y。
	const float BAR_HEIGHT = 16.0f;											//! バーの高さ。
	const float BAR_LEFT_X = -700.0f;										//! バーの左端。
	const float BAR_GUN_GAP = 12.0f;										//! バーと銃のすき間。
	const float BAR_RIGHT_X = GUN_POS.x - GUN_VISUAL_HALF - BAR_GUN_GAP;	//! 銃の手前。
	const float BAR_WIDTH = BAR_RIGHT_X - BAR_LEFT_X;						//! バー幅。
	const Vector3 BAR_POS = { BAR_LEFT_X + BAR_WIDTH * 0.5f, BAR_Y, 0.0f };	//! バー背景の中心。

	/*
	 * 穴位置は loading.png 実測。
	 * GetHolePosition() で銃と同じクォータニオンを Apply して回す。
	 */
	const Vector3 HOLE_OFFSET = { -10.5f, 14.0f, 0.0f };					//! 未回転の実測値。微調整は ±2。
	const float CIRCLE_SIZE = 92.0f;										//! 穴の内側(穴直径≈86〜90)。
	const float GLOW_INNER_SIZE = 92.0f;									//! 内側の光。
	const float GLOW_OUTER_SIZE = 92.0f;									//! 外側の光。
	const float KANJI_SCALE = 1.2f;										    //! 「読」の大きさ。

	/* 進捗の数値。*/
	const float PERCENT_OFFSET_Y = 40.0f;									//! 数値をバーより上にずらす量。
	const float PERCENT_SCALE = 0.8f;										//! 数値の大きさ。

	/* 色。RGBA。*/
	const Vector4 BACKDROP_COLOR = { 0.02f, 0.02f, 0.025f, 1.0f };			//! 幕。
	const Vector4 CIRCLE_COLOR = { 0.55f, 0.9f, 1.0f, 0.9f };				//! 穴の円。
	const Vector4 GLOW_COLOR = { 0.6f, 0.95f, 1.0f, 0.75f };				//! 円の光。
	const Vector4 BAR_BACK_COLOR = { 0.15f, 0.15f, 0.18f, 0.9f };			//! バーの背景。
	const Vector4 BAR_FILL_COLOR = { 0.75f, 0.92f, 1.0f, 1.0f };			//! バーの塗り。
	const Vector4 KANJI_COLOR = { 0.95f, 0.97f, 1.0f, 1.0f };				//! 「読」。
	const Vector4 PERCENT_COLOR = { 0.9f, 0.92f, 0.95f, 1.0f };				//! 数値。

	const float MIN_DISPLAY_SECONDS = 0.35f;								//! 一瞬で消える表示を防ぐ最短時間(秒)。
	const float RETURN_TO_TITLE_MIN_SECONDS = 0.28f;						//! タイトル戻りローディングの最短表示(秒)。
	const float RETURN_TO_TITLE_PROGRESS_SPEED = 4.0f;						//! タイトル戻り時、バーを満タンへ進める速さ。
	const float REVEAL_HOLD_SECONDS = 0.08f;								//! ChangeScene直後は黒のまま置き、Startスパイクを隠す時間(秒)。
	const float RETURN_TO_TITLE_REVEAL_HOLD = 0.0f;							//! タイトル戻りは黒待ちしない。
	const float FADE_IN_SECONDS = 0.2f;										//! 黒待ちのあと、黒幕を開ける時間(秒)。
	const float FADE_OUT_SECONDS = 0.18f;									//! タイトル戻り完了時の暗転所要時間(秒)。
	const float PROGRESS_FOLLOW_SPEED = 2.5f;								//! 表示進捗が実進捗へ寄る速さ（視認後だけ使う）。

	const Vector2 PIVOT_CENTER = { 0.5f, 0.5f };							//! スプライト中央。
	const Vector2 PIVOT_LEFT_CENTER = { 0.0f, 0.5f };						//! 左中心(左から伸ばす用)。

	/* 文字の光用の定数。*/
	const float SWEEP_PERIOD = 1.8f;										//! 1往復ではなく、左→右の周期(秒)。

	/**
	 * @brief 0〜1 に収める。
	 */
	float Clamp01(float value)
	{
		if (value < 0.0f)
			return 0.0f;
		if (value > 1.0f)
			return 1.0f;
		return value;
	}
}


namespace nsApp
{
	namespace nsScene
	{
		bool LoadingScene::Start()
		{
			/* ポーズからのタイトル戻りか。*/
			bReturnToTitle_ = (pGameFlow_ != nullptr && pGameFlow_->GetLoadingExit() == EnLoadingExit::Title);

			/* ロード中に生成するプレイヤーも、開始演出が終わるまで止める。*/
			nsSystem::SetCinematicActive(true);

			/* 本編入りだけ InGameLoader を進める。タイトル戻りは片付け済みなので読まない。*/
			if (!bReturnToTitle_)
			{
				nsSystem::nsLoading::InGameLoader& loader = nsSystem::nsLoading::InGameLoader::GetAsset();
				if (!loader.IsStarted())
				{
					loader.ResetProgress();
					loader.Start();
				}
			}

			/* 見た目の初期化（このフレームは黒幕の裏。固まりはREVEAL_HOLDで隠す）。*/
			InitBackdrop();
			InitGunMotif();
			InitProgressBar();
			InitFadeCurtain();

			/*
			 * 裏でファイルが進んでいても、見た目は0%から始める。
			 * 「開けたらもう半分」に見えないようにする。
			 */
			displayProgress_ = 0.0f;
			elapsed_ = 0.0f;
			fadeElapsed_ = 0.0f;
			fadeAlpha_ = 1.0f;
			isFadingOut_ = false;
			isFinished_ = false;
			isRevealStarted_ = false;
			ApplyProgressVisual(displayProgress_);
			UpdateFadeCurtain();

			nsSystem::nsLog::LoadingLog::Push(bReturnToTitle_ ? "loading return-to-title start" : "loading start");
			return true;
		}


		void LoadingScene::Update()
		{
			if (isFinished_)
				return;

			/* 経過時間を進める(重いフレーム直後のワープを防ぐため上限をかける)。*/
			const float dt = (std::min)(g_gameTime->GetFrameDeltaTime(), MAX_DELTA_TIME);
			elapsed_ += dt;

			/* 黒待ちが終わったらフェードイン開始フラグを立てる。*/
			const float revealHold = bReturnToTitle_ ? RETURN_TO_TITLE_REVEAL_HOLD : REVEAL_HOLD_SECONDS;
			if (!isRevealStarted_ && elapsed_ >= revealHold)
				isRevealStarted_ = true;

			/*
			 * 本編入りだけ、画面が見えてから重い Main 構築を始める。
			 * タイトル戻りはローダーを触らない。
			 */
			if (!bReturnToTitle_)
			{
				const float revealElapsed = elapsed_ - REVEAL_HOLD_SECONDS;
				const bool canBuildHeavy = isRevealStarted_ && revealElapsed >= FADE_IN_SECONDS;
				if (canBuildHeavy)
					nsSystem::nsLoading::InGameLoader::GetAsset().Update();
			}

			/* 完了後の暗転中ならフェード経過時間を進める。*/
			if (isFadingOut_)
				fadeElapsed_ += dt;

			/* 見た目の進捗を実進捗に寄せる。*/
			UpdateDisplayProgress(dt);
			UpdateSweepEffect(dt);
			UpdateFadeCurtain();
			TryFinishLoading();
		}


		void LoadingScene::Render(RenderContext& rc)
		{
			/* 奥から順に、幕・円の光・読・銃・バー・数値を描く。*/
			backdrop_.Draw(rc);
			circleFill_.Draw(rc);
			glowInner_.Draw(rc);
			glowOuter_.Draw(rc);
			sweepLight_.Draw(rc);
			kanji_.Draw(rc);
			gun_.Draw(rc);
			barBack_.Draw(rc);
			barFill_.Draw(rc);
			percentText_.Draw(rc);

			/* 開始時・完了時の暗転幕を最前面に描く。*/
			if (fadeAlpha_ > 0.001f)
				fadeCurtain_.Draw(rc);
		}


		void LoadingScene::InitBackdrop()
		{
			/* 画面全体を暗い幕で覆う。*/
			backdrop_.Init(BACKDROP_SPRITE_PATH, SCREEN_WIDTH, SCREEN_HEIGHT);
			backdrop_.SetPosition(Vector3::Zero);
			backdrop_.SetMulColor(BACKDROP_COLOR);
			backdrop_.Update();
		}


		void LoadingScene::InitGunMotif()
		{
			const Vector3 holePos = GetHolePosition();

			/* 穴を埋める円。進捗とは連動させず、穴の中心に固定する。*/
			circleFill_.Init(CIRCLE_FILL_PATH, CIRCLE_SIZE, CIRCLE_SIZE);
			circleFill_.SetPivot(PIVOT_CENTER);
			circleFill_.SetPosition(holePos);
			circleFill_.SetMulColor(CIRCLE_COLOR);
			circleFill_.SetScale({ 1.0f, 1.0f, 1.0f });
			circleFill_.Update();

			/* 内側の光。穴の中心に重ねる。*/
			glowInner_.Init(GLOW_INNER_PATH, GLOW_INNER_SIZE, GLOW_INNER_SIZE);
			glowInner_.SetPivot(PIVOT_CENTER);
			glowInner_.SetPosition(holePos);
			glowInner_.SetMulColor(GLOW_COLOR);
			glowInner_.Update();

			/* 外側の光。穴の中心に重ねる。*/
			/* スイープ用。左から右へ伸びるので左中心ピボット。*/
			glowOuter_.Init(GLOW_OUTER_PATH, CIRCLE_SIZE, CIRCLE_SIZE);
			glowOuter_.SetPivot(PIVOT_LEFT_CENTER);
			glowOuter_.SetPosition({ holePos.x - CIRCLE_SIZE * 0.5f, holePos.y, 0.0f });
			glowOuter_.SetMulColor(GLOW_COLOR);
			glowOuter_.SetScale({ 0.0f, 1.0f, 1.0f });
			glowOuter_.Update();

			/* 爪ハイライト。位置は動かさず、形の変化はシェーダー側。*/
			sweepLight_.Init(CIRCLE_FILL_PATH, CIRCLE_SIZE);
			sweepLight_.SetPosition(holePos);
			sweepLight_.SetPeriod(SWEEP_PERIOD);
			sweepLight_.SetClawSharp(3.0f);	//! 極座標シェーダー用。大きいほど両端が鋭い（旧の72は見えなくなる）。
			sweepLight_.SetClawGain(3.5f);	//! 円より明るくして移動を視認しやすくする。
			sweepLight_.SetMulColor({ 0.95f, 1.0f, 1.0f, 1.0f });

			/* 「読」は穴の中心。立てたまま、穴に収まる大きさにする。*/
			kanji_.SetText(L"読");
			kanji_.SetScale(KANJI_SCALE);
			kanji_.SetColor(KANJI_COLOR);
			{
				const Vector2 size = kanji_.MeasureText();
				kanji_.SetPosition(holePos.x - size.x * 0.5f, holePos.y + size.y * 0.5f, 0.0f);
			}

			/* 銃は手前。比率を守り、約45度傾ける。穴から円と読が見える。*/
			Quaternion gunRot = Quaternion::Identity;
			gunRot.SetRotationDegZ(GUN_ANGLE_DEG);
			gun_.Init(GUN_PATH, GUN_WIDTH, GUN_HEIGHT);
			gun_.SetPivot(PIVOT_CENTER);
			gun_.SetPosition(GUN_POS);
			gun_.SetRotation(gunRot);
			gun_.Update();
		}


		void LoadingScene::InitProgressBar()
		{
			/* バーの背景。画面下の長い帯。*/
			barBack_.Init(BACKDROP_SPRITE_PATH, BAR_WIDTH, BAR_HEIGHT);
			barBack_.SetPivot(PIVOT_CENTER);
			barBack_.SetPosition(BAR_POS);
			barBack_.SetMulColor(BAR_BACK_COLOR);
			barBack_.Update();

			/* 左基準で左から右へ伸びる塗り。*/
			barFill_.Init(BACKDROP_SPRITE_PATH, BAR_WIDTH, BAR_HEIGHT);
			barFill_.SetPivot(PIVOT_LEFT_CENTER);
			barFill_.SetPosition({ BAR_LEFT_X, BAR_Y, 0.0f });
			barFill_.SetMulColor(BAR_FILL_COLOR);
			barFill_.SetScale({ 0.0f, 1.0f, 1.0f });
			barFill_.Update();

			/* 数値はバー中央の上。*/
			percentText_.SetScale(PERCENT_SCALE);
			percentText_.SetColor(PERCENT_COLOR);
			percentText_.SetText(L"0%");
			{
				const Vector2 size = percentText_.MeasureText();
				percentText_.SetPosition(BAR_POS.x - size.x * 0.5f, BAR_Y + PERCENT_OFFSET_Y, 0.0f);
			}
		}


		void LoadingScene::InitFadeCurtain()
		{
			/* 画面全体を覆う黒幕。タイトル暗転からの引き継ぎ用に最初は不透明から始める。*/
			fadeCurtain_.Init(BACKDROP_SPRITE_PATH, SCREEN_WIDTH, SCREEN_HEIGHT);
			fadeCurtain_.SetPosition(Vector3::Zero);
			fadeCurtain_.SetMulColor({ 0.0f, 0.0f, 0.0f, 1.0f });
			fadeCurtain_.Update();
		}


		void LoadingScene::UpdateDisplayProgress(float dt)
		{
			/*
			 * 黒幕が開くまでは表示を0のままにする。
			 * 開けてから実進捗へゆっくり寄せる（ジャンプを目立たなくする）。
			 */
			const float revealHold = bReturnToTitle_ ? RETURN_TO_TITLE_REVEAL_HOLD : REVEAL_HOLD_SECONDS;
			const float revealElapsed = elapsed_ - revealHold;
			const bool canShowProgress = isRevealStarted_ && revealElapsed >= 0.0f;
			if (!canShowProgress)
			{
				displayProgress_ = 0.0f;
				ApplyProgressVisual(displayProgress_);
				return;
			}

			/* 実進捗に寄せる。暗転中は強制的に満タン表示。タイトル戻りは見た目だけ進める。*/
			float target = 1.0f;
			if (!isFadingOut_ && !bReturnToTitle_)
				target = nsSystem::nsLoading::InGameLoader::GetAsset().GetProgress();
			else if (!isFadingOut_ && bReturnToTitle_)
				target = Clamp01(elapsed_ * RETURN_TO_TITLE_PROGRESS_SPEED);

			const float follow = Clamp01(PROGRESS_FOLLOW_SPEED * dt);
			displayProgress_ += (target - displayProgress_) * follow;
			ApplyProgressVisual(displayProgress_);
		}


		void LoadingScene::UpdateSweepEffect(float dt)
		{
			/* 穴中心に固定。移動・回転・変形は sweepT がシェーダー内でやる。*/
			sweepLight_.SetPosition(GetHolePosition());
			sweepLight_.Update(dt);
		}


		void LoadingScene::UpdateFadeCurtain()
		{
			/* 完了後は暗転へ向かう。開始時は黒待ちのあとで明ける。*/
			const float revealHold = bReturnToTitle_ ? RETURN_TO_TITLE_REVEAL_HOLD : REVEAL_HOLD_SECONDS;
			if (isFadingOut_)
				fadeAlpha_ = Clamp01(fadeElapsed_ / FADE_OUT_SECONDS);
			else if (!isRevealStarted_)
				fadeAlpha_ = 1.0f;
			else
			{
				const float revealElapsed = elapsed_ - revealHold;
				fadeAlpha_ = 1.0f - Clamp01(revealElapsed / FADE_IN_SECONDS);
			}

			fadeCurtain_.SetMulColor({ 0.0f, 0.0f, 0.0f, fadeAlpha_ });
			fadeCurtain_.Update();

			/* FontRender は SpriteRender より手前に描かれるため、黒幕に合わせて文字もフェードさせる。*/
			const float textAlpha = 1.0f - fadeAlpha_;
			kanji_.SetColor({ KANJI_COLOR.x, KANJI_COLOR.y, KANJI_COLOR.z, KANJI_COLOR.w * textAlpha });
			percentText_.SetColor({ PERCENT_COLOR.x, PERCENT_COLOR.y, PERCENT_COLOR.z, PERCENT_COLOR.w * textAlpha });
		}


		void LoadingScene::ApplyProgressVisual(float progress)
		{
			const float p = Clamp01(progress);

			/* 円と光・読は進捗に連動させない。バーと数値だけ更新する。*/
			barFill_.SetScale({ p, 1.0f, 1.0f });
			barFill_.Update();

			wchar_t buffer[16];
			swprintf_s(buffer, L"%d%%", static_cast<int>(p * 100.0f + 0.5f));
			percentText_.SetText(buffer);
			{
				const Vector2 size = percentText_.MeasureText();
				percentText_.SetPosition(BAR_POS.x - size.x * 0.5f, BAR_Y + PERCENT_OFFSET_Y, 0.0f);
			}
		}


		void LoadingScene::TryFinishLoading()
		{
			/* 切替済みなら何もしない。*/
			if (isFinished_)
				return;

			/* タイトル戻りは最短表示だけ見て終了へ進む。*/
			if (bReturnToTitle_)
			{
				if (elapsed_ < RETURN_TO_TITLE_MIN_SECONDS || displayProgress_ < 0.98f)
					return;
			}
			else
			{
				/* 本編入りは最短表示＋必須読み込み完了を待つ。*/
				if (elapsed_ < MIN_DISPLAY_SECONDS)
					return;
				if (!nsSystem::nsLoading::InGameLoader::GetAsset().IsEssetialDone())
					return;
			}

			/* 本編入りは満タン表示のまま即 InGame へ（完了暗転の黒を挟まない）。*/
			if (!bReturnToTitle_)
			{
				displayProgress_ = 1.0f;
				ApplyProgressVisual(1.0f);
				isFinished_ = true;
				/* Intro 中も UI を抑止するため、シネマティックは落とさない。*/
				nsSystem::nsLog::LoadingLog::Push("loading end ...");
				pGameFlow_->ChangeScene(EnSceneID::InGame);
				return;
			}

			/* タイトル戻りは短く暗転してから切替。*/
			if (!isFadingOut_)
			{
				isFadingOut_ = true;
				displayProgress_ = 1.0f;
				ApplyProgressVisual(1.0f);
				return;
			}

			/* タイトル戻りだけ短く暗転してから切替。*/
			if (fadeElapsed_ >= FADE_OUT_SECONDS)
			{
				isFinished_ = true;
				nsSystem::SetCinematicActive(false);
				nsSystem::nsLog::LoadingLog::Push("loading return-to-title end");
				pGameFlow_->SetLoadingExit(EnLoadingExit::InGame);
				pGameFlow_->ChangeScene(EnSceneID::Title);
			}
		}


		Vector3 LoadingScene::GetHolePosition() const
		{
			/* 銃の穴の中心座標を返す。*/
			Quaternion gunRot = Quaternion::Identity;
			gunRot.SetRotationDegZ(GUN_ANGLE_DEG);

			/* 銃の穴の位置は、銃の中心からのオフセットを回転させて求める。*/
			Vector3 offset = HOLE_OFFSET;
			gunRot.Apply(offset);

			/* 銃の中心座標にオフセットを足す。*/
			return GUN_POS + offset;
		}

	}
}