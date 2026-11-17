#include "stdafx.h"
#include "LoadingScene.h"
#include "Src/Scene/GameFlow.h"
#include "Src/System/JobSystem/JobQueue.h"
#include "Src/System/LoadingLog.h"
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

	const float MIN_DISPLAY_SECONDS = 0.5f;									//! 一瞬で消える表示を防ぐ最短時間(秒)。
	const float PROGRESS_FOLLOW_SPEED = 8.0f;								//! 表示進捗が実進捗へ寄る速さ。

	/* 見積もり進捗の節目(本物の GetProgress が無い間の仮)。*/
	const float PROGRESS_STARTED = 0.12f;									//! ロード開始直後。
	const float PROGRESS_STAGE_CREATED = 0.45f;								//! Stage 生成済み。
	const float PROGRESS_STAGE_BOUND = 0.72f;								//! Stage::Bind 済み。
	const float PROGRESS_JOBS_IDLE = 0.88f;									//! ジョブが空になったとき。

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
			/* どのくらい読み込めばいいのか調べる。*/
			nsSystem::nsLoading::InGameLoader::GetAsset().ResetProgress();
			nsSystem::nsLoading::InGameLoader::GetAsset().Start();

			/* Start 直後の未完了読み込み作業の総数を覚えておく。*/
			totalJobsAtStart_ = nsJob::JobQueue::GetInstance().GetActiveJobCount();
			if (totalJobsAtStart_ < 1)
				totalJobsAtStart_ = 1;	

			/* 見た目の初期化。*/
			InitBackdrop();
			InitGunMotif();
			InitProgressBar();

			/* 進捗の初期化。*/
			displayProgress_ = 0.0f;
			elapsed_ = 0.0f;
			isFinished_ = false;
			ApplyProgressVisual(0.0f);

			/* InGameLoader の初期化。*/
			nsSystem::nsLog::LoadingLog::Push("loading start");
			nsSystem::nsLoading::InGameLoader::GetAsset().ResetProgress();
			nsSystem::nsLoading::InGameLoader::GetAsset().Start();
			return true;
		}


		void LoadingScene::Update()
		{
			/* 経過時間を進める。*/
			elapsed_ += g_gameTime->GetFrameDeltaTime();

			/* ステージ Bind のタイミングなどを進める。*/
			nsSystem::nsLoading::InGameLoader::GetAsset().Update();

			/* 見た目の進捗を実進捗に寄せる。*/
			UpdateDisplayProgress();
			UpdateSweepEffect();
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


		void LoadingScene::UpdateDisplayProgress()
		{
			const float target = EstimateProgress();
			const float dt = g_gameTime->GetFrameDeltaTime();
			const float follow = Clamp01(PROGRESS_FOLLOW_SPEED * dt);
			displayProgress_ += (target - displayProgress_) * follow;
			ApplyProgressVisual(displayProgress_);
		}


		void LoadingScene::UpdateSweepEffect()
		{
			/* 穴中心に固定。移動・回転・変形は sweepT がシェーダー内でやる。*/
			sweepLight_.SetPosition(GetHolePosition());
			sweepLight_.Update(g_gameTime->GetFrameDeltaTime());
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


		float LoadingScene::EstimateProgress() const
		{
			const nsSystem::nsLoading::InGameLoader& loader = nsSystem::nsLoading::InGameLoader::GetAsset();

			/* 必須が終わっていれば満タン。*/
			if (loader.IsEssetialDone())
				return 1.0f;

			/* 未完了ジョブの数を調べる。*/
			const int remain = nsJob::JobQueue::GetInstance().GetActiveJobCount();
			const float doneRatio = 1.0f - Clamp01(static_cast<float>(remain) / static_cast<float>(totalJobsAtStart_));

			/* 読み込み中は 12%〜72% のあいだで動かす。*/
			float progress = PROGRESS_STARTED + (PROGRESS_STAGE_BOUND - PROGRESS_STARTED) * doneRatio;

			/* Stage が生成済みなら、進捗を少し上げる。*/
			const nsActor::Stage* pStage = loader.GetStage();
			if (pStage != nullptr && progress < PROGRESS_STAGE_CREATED)
				progress = PROGRESS_STAGE_CREATED;

			/* Stage が Bind 済みなら、進捗を少し上げる。*/
			if (pStage != nullptr && pStage->IsBinded() && progress < PROGRESS_STAGE_BOUND)
				progress = PROGRESS_STAGE_BOUND;

			/* ジョブが空になったら、進捗を少し上げる。*/
			if (remain == 0 && progress < PROGRESS_JOBS_IDLE)
				progress = PROGRESS_JOBS_IDLE;
			
			/* 0〜1 に収める。*/
			return Clamp01(progress);
		}


		void LoadingScene::TryFinishLoading()
		{
			/* まだ表示時間が短い、または切替済みなら何もしない。*/
			if (isFinished_ || elapsed_ < MIN_DISPLAY_SECONDS)
				return;

			/* 必須読み込み＋ Stage::Bind ＋ Player BindModels が終わるまで待つ。*/
			if (!nsSystem::nsLoading::InGameLoader::GetAsset().IsEssetialDone())
				return;

			/* 見た目の進捗を満タンにして、バーと数値を更新する。*/
			displayProgress_ = 1.0f;
			ApplyProgressVisual(1.0);

			/* ここまで来たら、InGame へ切替。*/
			isFinished_ = true;
			nsSystem::nsLog::LoadingLog::Push("loading end ...");
			pGameFlow_->ChangeScene(EnSceneID::InGame);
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