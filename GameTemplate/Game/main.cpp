#include "stdafx.h"
#include "system/system.h"
#include "Src/Scene/GameFlow.h"
#include "Src/InputObserver.h"
#include "Src/Input/CursorLocker/InputMapper.h"
#include "Src/System/JobSystem/JobQueue.h"
#include "Src/System/LoadingLog.h"
#include "Src/System/GamePause.h"

#include "Src/Sound/SoundManager.h"
#include "Game.h"
#include "../System/GraphicSetting/Src/GraphicsSetting.h"

// K2EngineLowのグローバルアクセスポイント。
K2EngineLow* g_k2EngineLow = nullptr;

namespace
{
	const auto THREAD_NUM = 2;	// 今回あつかうスレッド数。 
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

	// 拡張分。
	// グラフィックスの設定をロードする。
	nsApp::nsData::GraphicsSetting::Get().Load();

	// ★乱数シードを初期化する。
	// これが無いと rand()（クリティカル抽選・スキル発動抽選など）が毎起動まったく
	// 同じ出目になり、「確率」が固定パターンになってしまう。起動時に一度だけ種を蒔く。
	srand(static_cast<unsigned int>(time(nullptr)));

	// ゲームの初期化。
	InitGame(hInstance, hPrevInstance, lpCmdLine, nCmdShow, TEXT("RUST GUN BULLET REQUIEM_Window"));

	// k2EngineLowの初期化。
	g_k2EngineLow = new K2EngineLow();
	g_k2EngineLow->Init(g_hWnd, FRAME_BUFFER_W, FRAME_BUFFER_H);

	// ジョブシステムの初期化。
	// 今回のスレッド数は4本で起動する。
	nsApp::nsSystem::nsLog::LoadingLog::Start();	// ログ出力スレッドを起動する。
	nsApp::nsSystem::nsLog::LoadingLog::Push("LoadingLog start");
	nsApp::nsJob::JobQueue::GetInstance().Startup(THREAD_NUM);

	// ゲームフローを生成。
	NewGO<nsApp::nsScene::GameFlow>(0, "gameFlow");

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

		// ポーズ解除直後、Esc を離すまで Pause トリガーを無視する。
		for (int i = 0; i < nsK2EngineLow::GamePad::CONNECT_PAD_MAX; ++i)
		{
			// ゲームパッドの更新処理を呼び出す。
			if (g_pad[0] != nullptr)
				g_pad[0]->Update();
		}

		/* 一時確認。約1秒に1回だけ出す。*/
		static int s_padLogCool = 0;
		if (++s_padLogCool >= 60)
		{
			s_padLogCool = 0;

			XINPUT_STATE state{};
			XInputGetState(0, &state);

			const Vector2 move = mapper.GetMoveAxis();

			char buf[256];
			sprintf_s(buf,
				"rawLX=%d rawA=%d  gpadLX=%.2f gpadA=%d  move=%.2f,%.2f\n",
				(int)state.Gamepad.sThumbLX,
				(state.Gamepad.wButtons & XINPUT_GAMEPAD_A) ? 1 : 0,
				g_pad[0]->GetLStickXF(),
				g_pad[0]->IsPress(nsK2EngineLow::enButtonA) ? 1 : 0,
				move.x, move.y);
			OutputDebugStringA(buf);
		}

		// UI Context 評価済みの共有 Mapper。main で Update 済みであること。
		mapper.Update(g_gameTime->GetFrameDeltaTime());

		// 入力管理の更新処理を呼び出す。
		nsApp::nsData::InputObserver::Get().BeginFrame();

		// ジョブシステムの更新処理を呼び出す →　メインスレッド専用の処理を 8ms まで進行。
		nsApp::nsJob::JobQueue::GetInstance().PumpMain();
		// サウンド管理の更新処理を呼び出す。
		NewGO<nsApp::SoundManagerObject>(0, "soundManager");

		// ゲームオブジェクトマネージャーの更新処理を呼び出す。
		g_k2EngineLow->ExecuteUpdate();

		/* 設定画面で変えた値を、その場で画面と音へ反映する。 */
		nsApp::nsData::GraphicsSetting& setting = nsApp::nsData::GraphicsSetting::Get();
		g_renderingEngine->SetSceneBrightness(setting.GetBrightness());
		g_renderingEngine->isMotionBlurEnabled = setting.GetVideo().IsON(nsApp::nsData::VideoItem::MotionBlur);

		// 音量設定を反映する。
		if (g_soundEngine != nullptr)
		{
			const float master = setting.GetSound().IsON(nsApp::nsData::SoundItem::Mute) ? 0.0f : setting.GetSound().Get(nsApp::nsData::SoundItem::Master);
			g_soundEngine->SetMasterVolume(master);
			g_soundEngine->SetBgmVolume(setting.GetSound().Get(nsApp::nsData::SoundItem::Bgm));
			g_soundEngine->SetSeVolume(setting.GetSound().Get(nsApp::nsData::SoundItem::Se));
		}

		/* 振動オフのときはモーターを止める。オンでも、今は振動を出す処理がゲーム側に無い。 */
		if (!setting.GetControl().IsON(nsApp::nsData::ControlItem::Vibration))
		{
			XINPUT_VIBRATION vibration = {};
			for (int pad = 0; pad < nsK2EngineLow::GamePad::CONNECT_PAD_MAX; pad++)
				XInputSetState(pad, &vibration);
		}

		// フレームレート設定を反映する。
		const int frameRate = setting.GetVideo().GetIndex(nsApp::nsData::VideoItem::FrameRate);
		if (frameRate == 0)
			g_k2EngineLow->SetFrameRateMode(K2EngineLow::enFrameRateMode_Fix, 30);
		else if (frameRate == 1)
			g_k2EngineLow->SetFrameRateMode(K2EngineLow::enFrameRateMode_Fix, 60);
		else
			g_k2EngineLow->SetFrameRateMode(K2EngineLow::enFrameRateMode_Variable, 240);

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

	return 0;
}

