#include "stdafx.h"
#include "system/system.h"
#include "Src/Scene/GameFlow.h"
#include "Src/InputObserver.h"
#include "Src/Input/CursorLocker/InputMapper.h"
#include "Src/System/JobSystem/JobQueue.h"
#include "Src/System/LoadingLog.h"
#include "Src/System/GamePause.h"

#include "Src/Sound/SoundManager.h"
#include "Src/Debug/MenuSmokeTest.h"
#include "Game.h"
#include "../System/GraphicSetting/Src/GraphicsSetting.h"

// K2EngineLowのグローバルアクセスポイント。
K2EngineLow* g_k2EngineLow = nullptr;

namespace
{
	constexpr int THREAD_NUM = 2;					//! ジョブシステムで使うワーカースレッド数。
	constexpr float INITIAL_BRIGHTNESS = 0.0f;		//! 未適用キャッシュ用の明るさ初期値。
	constexpr float UNSET_VOLUME = -1.0f;			//! 未適用キャッシュ用の音量初期値。
	constexpr float MUTE_VOLUME = 0.0f;				//! ミュート時の音量。
	constexpr int UNSET_FRAME_RATE_INDEX = -1;		//! 未適用キャッシュ用のフレームレート初期値。
	constexpr int FRAME_RATE_INDEX_30 = 0;			//! フレームレート設定インデックス：30fps 固定。
	constexpr int FRAME_RATE_INDEX_60 = 1;			//! フレームレート設定インデックス：60fps 固定。
	constexpr int FRAME_RATE_FPS_30 = 30;			//! 30fps 固定時の目標 FPS。
	constexpr int FRAME_RATE_FPS_60 = 60;			//! 60fps 固定時の目標 FPS。
	constexpr int FRAME_RATE_FPS_VARIABLE = 240;	//! 可変フレームレート時の上限 FPS。
	constexpr int FIRST_PAD_INDEX = 0;				//! ゲームパッド走査の開始ポート番号。

	/**
	 * @struct AppliedRuntimeSettings
	 * @brief  毎フレーム同じ設定を反映し続けないための前回適用値キャッシュ。
	 */
	struct AppliedRuntimeSettings
	{
		bool bInitialized_ = false;						//! 初回反映済みか。
		float fBrightness_ = INITIAL_BRIGHTNESS;		//! 前回反映した画面の明るさ。
		bool bMotionBlur_ = false;						//! 前回反映したモーションブラー有効状態。
		float fMasterVolume_ = UNSET_VOLUME;			//! 前回反映したマスター音量。
		float fBgmVolume_ = UNSET_VOLUME;				//! 前回反映した BGM 音量。
		float fSeVolume_ = UNSET_VOLUME;				//! 前回反映した SE 音量。
		bool bVibrationOn_ = true;						//! 前回反映した振動設定。
		int iFrameRateIndex_ = UNSET_FRAME_RATE_INDEX;	//! 前回反映したフレームレート設定インデックス。
	};

	/**
	 * @brief 映像設定（明るさ・モーションブラー）を変化時のみ描画エンジンへ反映する。
	 * @param setting 現在の設定。
	 * @param cache   前回適用値キャッシュ。
	 */
	void ApplyVideoSettings(const nsApp::nsData::GraphicsSetting& setting, AppliedRuntimeSettings& cache)
	{
		/* 明るさが初回または変更時だけ描画エンジンへ反映する。*/
		if (!cache.bInitialized_ || setting.GetBrightness() != cache.fBrightness_)
		{
			cache.fBrightness_ = setting.GetBrightness();
			g_renderingEngine->SetSceneBrightness(cache.fBrightness_);
		}

		/* モーションブラーが初回または変更時だけ描画エンジンへ反映する。*/
		if (!cache.bInitialized_ || setting.GetVideo().IsON(nsApp::nsData::VideoItem::MotionBlur) != cache.bMotionBlur_)
		{
			cache.bMotionBlur_ = setting.GetVideo().IsON(nsApp::nsData::VideoItem::MotionBlur);
			g_renderingEngine->isMotionBlurEnabled = cache.bMotionBlur_;
		}
	}

	/**
	 * @brief 音量設定（Master / BGM / SE）を変化時のみサウンドエンジンへ反映する。
	 * @param setting 現在の設定。
	 * @param cache   前回適用値キャッシュ。
	 */
	void ApplySoundSettings(const nsApp::nsData::GraphicsSetting& setting, AppliedRuntimeSettings& cache)
	{
		/* サウンドエンジン未初期化なら何もしない。*/
		if (g_soundEngine == nullptr)
			return;

		/* ミュートを加味したマスター音量を変化時のみ反映する。*/
		const float fMaster = setting.GetSound().IsON(nsApp::nsData::SoundItem::Mute)
			? MUTE_VOLUME
			: setting.GetSound().Get(nsApp::nsData::SoundItem::Master);
		if (!cache.bInitialized_ || fMaster != cache.fMasterVolume_)
		{
			cache.fMasterVolume_ = fMaster;
			g_soundEngine->SetMasterVolume(cache.fMasterVolume_);
		}

		/* BGM 音量を変化時のみ反映する。*/
		if (!cache.bInitialized_ || setting.GetSound().Get(nsApp::nsData::SoundItem::Bgm) != cache.fBgmVolume_)
		{
			cache.fBgmVolume_ = setting.GetSound().Get(nsApp::nsData::SoundItem::Bgm);
			g_soundEngine->SetBgmVolume(cache.fBgmVolume_);
		}

		/* SE 音量を変化時のみ反映する。*/
		if (!cache.bInitialized_ || setting.GetSound().Get(nsApp::nsData::SoundItem::Se) != cache.fSeVolume_)
		{
			cache.fSeVolume_ = setting.GetSound().Get(nsApp::nsData::SoundItem::Se);
			g_soundEngine->SetSeVolume(cache.fSeVolume_);
		}
	}

	/**
	 * @brief 振動設定がオフになった瞬間（または起動時オフ）だけ全ポートのモーターを止める。
	 * @param setting 現在の設定。
	 * @param cache   前回適用値キャッシュ。
	 */
	void ApplyVibrationSettings(const nsApp::nsData::GraphicsSetting& setting, AppliedRuntimeSettings& cache)
	{
		/* 振動がオフになった瞬間（または起動時オフ）だけ全ポートのモーターを止める。*/
		const bool bVibrationOn = setting.GetControl().IsON(nsApp::nsData::ControlItem::Vibration);
		if (!bVibrationOn && (!cache.bInitialized_ || cache.bVibrationOn_))
		{
			XINPUT_VIBRATION vibration = {};
			for (int pad = FIRST_PAD_INDEX; pad < nsK2EngineLow::GamePad::CONNECT_PAD_MAX; ++pad)
				XInputSetState(pad, &vibration);
		}

		/* 次フレームの差分比較用に現在値を残す。*/
		cache.bVibrationOn_ = bVibrationOn;
	}

	/**
	 * @brief フレームレート設定を変化時のみエンジンへ反映する。
	 * @param setting 現在の設定。
	 * @param cache   前回適用値キャッシュ。
	 */
	void ApplyFrameRateSettings(const nsApp::nsData::GraphicsSetting& setting, AppliedRuntimeSettings& cache)
	{
		/* 前回と同じフレームレート設定なら再適用しない。*/
		if (cache.bInitialized_ && setting.GetVideo().GetIndex(nsApp::nsData::VideoItem::FrameRate) == cache.iFrameRateIndex_)
			return;

		/* 設定インデックスに応じたフレームレートモードをエンジンへ反映する。*/
		cache.iFrameRateIndex_ = setting.GetVideo().GetIndex(nsApp::nsData::VideoItem::FrameRate);
		if (cache.iFrameRateIndex_ == FRAME_RATE_INDEX_30)
			g_k2EngineLow->SetFrameRateMode(K2EngineLow::enFrameRateMode_Fix, FRAME_RATE_FPS_30);
		else if (cache.iFrameRateIndex_ == FRAME_RATE_INDEX_60)
			g_k2EngineLow->SetFrameRateMode(K2EngineLow::enFrameRateMode_Fix, FRAME_RATE_FPS_60);
		else
			g_k2EngineLow->SetFrameRateMode(K2EngineLow::enFrameRateMode_Variable, FRAME_RATE_FPS_VARIABLE);
	}

	/**
	 * @brief 設定画面の値が前回から変わった項目だけを各エンジンへ反映する。
	 * @param cache 前回適用値キャッシュ。
	 */
	void ApplyRuntimeSettingsIfChanged(AppliedRuntimeSettings& cache)
	{
		/* 現在の設定を取得し、各カテゴリで差分がある項目だけ反映する。*/
		const nsApp::nsData::GraphicsSetting& setting = nsApp::nsData::GraphicsSetting::Get();
		ApplyVideoSettings(setting, cache);
		ApplySoundSettings(setting, cache);
		ApplyVibrationSettings(setting, cache);
		ApplyFrameRateSettings(setting, cache);

		/* 初回反映完了を記録する。*/
		cache.bInitialized_ = true;
	}
}


// =====================================================================
// ★追加：カレントディレクトリ（作業フォルダ）を「Assets が存在する場所」に固定する。
//
// このゲームは "Assets/..." という相対パスでアセット読み込みやセーブ
// （ranking.json / highscores.json）を行っている。そのため実行時のCWDが
// Game/ 以外だと、アセットが読めずセーブも別の場所に書かれてしまう。
// PVLauncher やショートカットから起動されるとCWDがずれるため、
// 起動直後に exe の場所から上方向へ Assets フォルダを探し、CWDをそこへ固定する。
// これでどこから起動されても、アセット読込とセーブ先が必ず一致する。
// =====================================================================
static void FixWorkingDirectoryToAssetsRoot()
{
	wchar_t exePath[MAX_PATH] = { 0 };
	if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) == 0) return;

	// exe のあるフォルダを起点に、最大8階層まで親をたどって "Assets" を探す。
	std::wstring dir(exePath);
	size_t slash = dir.find_last_of(L"\\/");
	if (slash == std::wstring::npos) return;
	dir = dir.substr(0, slash);

	for (int i = 0; i < 8; ++i) {
		std::wstring candidate = dir + L"\\Assets";
		DWORD attr = GetFileAttributesW(candidate.c_str());
		if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
			SetCurrentDirectoryW(dir.c_str());
			return;
		}
		// 1つ上の親フォルダへ。
		size_t up = dir.find_last_of(L"\\/");
		if (up == std::wstring::npos) break;
		dir = dir.substr(0, up);
	}
	// Assets が見つからなければCWDは変更しない（従来どおりの挙動を維持）。
}


/// <summary>
/// メイン関数
/// </summary>
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow)
{
	// ★アセット読み込み・セーブより前に作業フォルダを確定させる。
	FixWorkingDirectoryToAssetsRoot();

	/* タイトルメニュー入力の自動検証。結果は menu_smoke_result.txt。*/
	if (lpCmdLine != nullptr && wcsstr(lpCmdLine, L"-menuSmokeTest") != nullptr)
	{
		nsApp::nsDebug::IsMenuSmokeTest() = true;
		nsApp::nsDebug::BeginMenuSmokeLog();
	}

	/* 本編の一連動作チェック（Title→Loading→Intro→Playing→射撃→敵湧き→ポーズ）。*/
	if (lpCmdLine != nullptr && wcsstr(lpCmdLine, L"-inGameSmokeTest") != nullptr)
	{
		nsApp::nsDebug::IsInGameSmokeTest() = true;
		nsApp::nsDebug::BeginInGameSmokeLog();
	}

	// 拡張分。
	// グラフィックスの設定をロードする。
	nsApp::nsData::GraphicsSetting::Get().Load();

	// ★乱数シードを初期化する。
	// これが無いと rand()（クリティカル抽選・スキル発動抽選など）が毎起動まったく
	// 同じ出目になり、「確率」が固定パターンになってしまう。起動時に一度だけ種を蒔く。
	srand(static_cast<unsigned int>(time(nullptr)));

	// ゲームの初期化。
	InitGame(hInstance, hPrevInstance, lpCmdLine, nCmdShow, TEXT("RUST GUN BULLET REQUIEM_Window"));
	if (nsApp::nsDebug::IsInGameSmokeTest())
		nsApp::nsDebug::AppendInGameSmokeLog("init_game_ok");

	// k2EngineLowの初期化。
	g_k2EngineLow = new K2EngineLow();
	g_k2EngineLow->Init(g_hWnd, FRAME_BUFFER_W, FRAME_BUFFER_H);
	if (nsApp::nsDebug::IsInGameSmokeTest())
		nsApp::nsDebug::AppendInGameSmokeLog("k2_init_ok");

	// ジョブシステムの初期化。
	// 今回のスレッド数は4本で起動する。
	nsApp::nsSystem::nsLog::LoadingLog::Start();	// ログ出力スレッドを起動する。
	nsApp::nsSystem::nsLog::LoadingLog::Push("LoadingLog start");
	nsApp::nsJob::JobQueue::GetInstance().Startup(THREAD_NUM);

	// ゲームフローを生成。
	NewGO<nsApp::nsScene::GameFlow>(0, "gameFlow");
	// サウンド管理の更新処理を呼び出す。
	NewGO<nsApp::SoundManagerObject>(0, "soundManager");


	AppliedRuntimeSettings appliedSettings;
	while (DispatchWindowMessage() && g_gameLoop.m_isLoop == true)
	{
		// フレームの開始時に呼び出す必要がある処理を実行
		g_k2EngineLow->BeginFrame();

		// InputManager を取得し、更新を行う。
		nsApp::nsInput::InputMapper& mapper = nsApp::nsInput::InputMapper::GetInputManager();
		
		// ポーズ中は UI Context＋カーソル表示。解除でゲームプレイ Context＋ロック。
		if (nsApp::nsSystem::IsGamePaused())
			mapper.UseUIContext();
		else
			mapper.UseGameplayContext();

		// ゲームパッドの更新処理を呼び出す。
		if (g_pad[0] != nullptr)
			g_pad[0]->Update();

		// UI Context 評価済みの共有 Mapper。main で Update 済みであること。
		mapper.Update(g_gameTime->GetFrameDeltaTime());

		// 入力管理の更新処理を呼び出す。
		nsApp::nsData::InputObserver::Get().BeginFrame();

		// ジョブシステムの更新処理を呼び出す →　メインスレッド専用の処理を 8ms まで進行。
		nsApp::nsJob::JobQueue::GetInstance().PumpMain();

		// ゲームオブジェクトマネージャーの更新処理を呼び出す。
		g_k2EngineLow->ExecuteUpdate();

		/* 設定画面で変えた値を、変化があった項目だけ画面と音へ反映する。 */
		ApplyRuntimeSettingsIfChanged(appliedSettings);

		// ゲームオブジェクトマネージャーの描画処理を呼び出す。
		g_k2EngineLow->ExecuteRender();

		// デバッグ描画処理を実行する。
		g_k2EngineLow->DebubDrawWorld();

		// フレームの終了時に呼び出す必要がある処理を実行。
		g_k2EngineLow->EndFrame();
	}

	// ゲームの終了処理。
	nsApp::nsJob::JobQueue::GetInstance().Shutdown();
	delete g_k2EngineLow;
	nsK2EngineLow::Shader::ReleaseCache();

	return 0;
}

