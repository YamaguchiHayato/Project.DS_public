#include "stdafx.h"
#include "PauseUI.h"
#include "Src/UI/Option/OptionStyle.h"
#include "Src/UI/Option/OptionUI.h"
#include "Src/UI/Title/TitleShared.h"
#include "Src/System/GamePause.h"
#include "Src/Input/MenuRawInput.h"
#include "Src/Sound/SoundManager.h"


namespace
{
	using namespace nsApp::nsUI::nsMenuRawInput;

	/* --- 生成 --- */
	constexpr int OPTION_GO_PRIORITY = 1; //! OptionUI の優先度。PauseUI(0) より後に更新して同フレーム入力する。

	/* --- カーソル --- */
	constexpr int CURSOR_MIN_INDEX = 0; //! 先頭行。
	constexpr int HOVER_NONE = -1; //! どの行にも乗っていない。
	constexpr int CURSOR_STEP = 1; //! 1回の移動で進む行数。

	/* --- マウスホイール --- */
	constexpr int WHEEL_SCROLL_UP_THRESHOLD = 0; //! これより大きければ奥回転。
	constexpr int WHEEL_SCROLL_DOWN_THRESHOLD = 0; //! これより小さければ手前回転。

	/* --- 座標の原点寄せ --- */
	constexpr float ORIGIN_X = 0.0f;
	constexpr float ORIGIN_Y = 0.0f;

	/* --- 画面全体の暗い幕 --- */
	constexpr float PAUSE_DIM_R = 0.0f;
	constexpr float PAUSE_DIM_G = 0.0f;
	constexpr float PAUSE_DIM_B = 0.0f;
	constexpr float PAUSE_DIM_A = 0.7f;
	const Vector4 PAUSE_DIM = { PAUSE_DIM_R, PAUSE_DIM_G, PAUSE_DIM_B, PAUSE_DIM_A };

	/* --- 中央パネル --- */
	constexpr float PANEL_CENTER_X = 0.0f;
	constexpr float PANEL_CENTER_Y = 20.0f;
	constexpr float PANEL_WIDTH = 720.0f;
	constexpr float PANEL_HEIGHT = 520.0f;
	const Vector2 PANEL_CENTER = { PANEL_CENTER_X, PANEL_CENTER_Y };
	const Vector2 PANEL_SIZE = { PANEL_WIDTH, PANEL_HEIGHT };

	/* --- 見出し --- */
	constexpr float TITLE_POS_X = 0.0f;
	constexpr float TITLE_POS_Y = 220.0f;
	constexpr float TITLE_SCALE = 1.0f;
	const Vector2 TITLE_POS = { TITLE_POS_X, TITLE_POS_Y };

	/* --- 区切り線 --- */
	constexpr float LINE_CENTER_X = 0.0f;
	constexpr float LINE_CENTER_Y = 175.0f;
	constexpr float LINE_WIDTH = 560.0f;
	constexpr float LINE_THICKNESS = 4.0f;
	const Vector2 LINE_CENTER = { LINE_CENTER_X, LINE_CENTER_Y };
	const Vector2 LINE_SIZE = { LINE_WIDTH, LINE_THICKNESS };

	/* --- 行 --- */
	constexpr float ROW_TOP_Y = 80.0f;
	constexpr float ROW_HEIGHT = 70.0f;
	constexpr float ROW_BAND_WIDTH = 560.0f;
	constexpr float ROW_BAND_HEIGHT = 56.0f;
	constexpr float ROW_CENTER_X = 0.0f;
	constexpr float LABEL_SCALE = 0.7f;
	const Vector2 ROW_BAND_SIZE = { ROW_BAND_WIDTH, ROW_BAND_HEIGHT };
	const Vector2 ROW_IDLE_SIZE = { ROW_BAND_WIDTH, ROW_BAND_HEIGHT };

	/* --- ガイド --- */
	constexpr float GUIDE_POS_X = 0.0f;
	constexpr float GUIDE_POS_Y = -220.0f;
	constexpr float GUIDE_SCALE = 0.4f;
	const Vector2 GUIDE_POS = { GUIDE_POS_X, GUIDE_POS_Y };

	/* キー用／パッド用の操作ガイド。*/
	const wchar_t* GUIDE_TEXT_KB = L"Esc 戻る   WS 選択   Enter 決定";
	const wchar_t* GUIDE_TEXT_PAD = L"B 戻る   十字 選択   A 決定";
}


namespace nsApp
{
	namespace nsUI
	{
		PauseUI::~PauseUI()
		{
			/* 事前生成した Option を片付ける。*/
			if (pOptionUI_ != nullptr)
			{
				DeleteGO(pOptionUI_);
				pOptionUI_ = nullptr;
			}
		}


		bool PauseUI::Start()
		{
			/* 文字と枠の描画準備。入力の種まきは Update のポーズ突入時に行う。*/
			canvas_.Start();
			guideText_.SetTexts(GUIDE_TEXT_KB, GUIDE_TEXT_PAD);

			/* Option を事前生成し、開くまで非表示にする（同フレーム入力のため）。*/
			EnsureOptionOverlay();
			return true;
		}


		void PauseUI::Update()
		{
			/* ポーズ中だけ更新する。*/
			const bool nowPaused = nsSystem::IsGamePaused() && !nsSystem::IsCinematicActive();

			/*
			 * 今フレームからポーズに入ったとき。
			 * UseUIContext の Rebuild 直後は、開くに使ったキー／ボタンが Pressed の誤エッジになる。
			 * ここでは Mapper 側の結果を1回捨てるフラグを立て、同じ入力で即座に閉じないようにする。
			 */
			if (nowPaused && !visible_)
			{
				/* ポーズ画面を開いた際のSEを再生する。*/
				PlaySystemSE(enSoundKind_OpenPause);

				/* 押しっぱなしを新規入力にしない。*/
				wasW_ = nsMenuRawInput::IsKeyOrDown('W', VK_UP);
				wasS_ = nsMenuRawInput::IsKeyOrDown('S', VK_DOWN);
				wasEnter_ = nsMenuRawInput::IsKeyDown(VK_RETURN);
				wasEscape_ = nsMenuRawInput::IsKeyDown(VK_ESCAPE);
				bool stickUp = false;
				bool stickDown = false;
				bool stickLeft = false;
				bool stickRight = false;
				nsMenuRawInput::ReadPadStickMenu(stickUp, stickDown, stickLeft, stickRight);

				/* stickLeft / stickRight はポーズでは未使用。*/
				wasPadUp_ = nsMenuRawInput::IsPadOrStickDown(nsK2EngineLow::enButtonUp, stickUp);
				wasPadDown_ = nsMenuRawInput::IsPadOrStickDown(nsK2EngineLow::enButtonDown, stickDown);
				wasPadA_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonA);
				wasPadB_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonB);
			}

			/* ポーズ中だけ表示・入力する。*/
			visible_ = nowPaused;
			if (!visible_)
				return;

			/* オプション中はポーズメニューの入力を止める。*/
			if (UpdateOption())
				return;

			/* 論理入力（KB/パッド）→ マウスの順。*/
			UpdateMenuInput();
			UpdateMouse();
		}


		void PauseUI::Render(RenderContext& rc)
		{
			/* ポーズ中だけ描画する。*/
			if (!visible_)
				return;

			/* オプション中はポーズメニューを隠す（OptionUI 側が描く）。*/
			if (pOptionUI_ != nullptr && pOptionUI_->IsOpen())
				return;

			/* 描画直前にもカーソル位置を Clamp する。*/
			canvas_.Begin();

			/* 画面全体の暗い幕。*/
			const Vector2 screenCenter = { ORIGIN_X, ORIGIN_Y };
			const Vector2 screenSize = { static_cast<float>(FRAME_BUFFER_W), static_cast<float>(FRAME_BUFFER_H) };
			canvas_.DrawBox(screenCenter, screenSize, PAUSE_DIM);

			/* 中央パネル。*/
			canvas_.DrawBox(PANEL_CENTER, PANEL_SIZE, nsOptionStyle::IDLE_COLOR);

			/* 見出しと区切り線。*/
			canvas_.DrawString(rc, L"PAUSE", TITLE_POS, TITLE_SCALE, nsOptionStyle::TEXT_LIGHT, TextAlign::Center);
			canvas_.DrawBox(LINE_CENTER, LINE_SIZE, nsOptionStyle::LINE_COLOR);

			/* メニュー行。*/
			for (int i = CURSOR_MIN_INDEX; i < PAUSE_ENTRY_COUNT; i++)
			{
				/* 行の中心座標。*/
				const float y = ROW_TOP_Y - ROW_HEIGHT * static_cast<float>(i);
				const Vector2 rowCenter = { ROW_CENTER_X, y };
				const bool selected = (i == cursor_);

				/* 選択中の行は帯を描く。*/
				if (selected)
					canvas_.DrawBox(rowCenter, ROW_BAND_SIZE, nsOptionStyle::SELECT_COLOR);
				else
					canvas_.DrawBox(rowCenter, ROW_IDLE_SIZE, nsOptionStyle::GAUGE_BACK_COLOR);

				/* 行の文字。*/
				const Vector4 color = selected ? nsOptionStyle::TEXT_DARK : nsOptionStyle::TEXT_LIGHT;
				canvas_.DrawString(rc, PAUSE_ENTRIES[i].label, rowCenter, LABEL_SCALE, color, TextAlign::Center);
			}

			/* 操作ガイド。*/
			canvas_.DrawString(rc, guideText_.GetText(), GUIDE_POS, GUIDE_SCALE, nsOptionStyle::TEXT_LIGHT, TextAlign::Center);
		}


		EnPauseCommand PauseUI::PopCommand()
		{
			/* 保留中のコマンドを返し、未決定に戻す。*/
			const EnPauseCommand command = pending_;
			pending_ = EnPauseCommand::None;
			return command;
		}


		void PauseUI::DecideCurrent()
		{
			/* カーソルが範囲外なら何もしない。*/
			if (cursor_ < CURSOR_MIN_INDEX || cursor_ >= PAUSE_ENTRY_COUNT)
				return;

			/* 決定した行のコマンドを保留する。*/
			const EnPauseCommand command = PAUSE_ENTRIES[cursor_].command;

			/* ゲームに戻る。*/
			if (command == EnPauseCommand::Resume)
			{
				nsSystem::SetGamePaused(false);
				return;
			}

			/* オプションを開く。*/
			if (command == EnPauseCommand::Option)
			{
				OpenOption();
				return;
			}

			/* タイトルへ戻るなどはシーン側へ渡す。*/
			pending_ = command;
		}


		void PauseUI::EnsureOptionOverlay()
		{
			/* 既存があればそれを閉じた状態で使う。*/
			if (pOptionUI_ == nullptr)
				pOptionUI_ = FindGO<OptionUI>(nsTitleShared::GO_NAME_OPTION_UI);

			if (pOptionUI_ == nullptr)
			{
				pOptionUI_ = NewGO<OptionUI>(OPTION_GO_PRIORITY, nsTitleShared::GO_NAME_OPTION_UI);
				pOptionUI_->PrepareAsOverlay();
				return;
			}

			/* 既にあれば待機状態へ。*/
			pOptionUI_->PrepareAsOverlay();
		}


		void PauseUI::OpenOption()
		{
			/* 事前生成が無ければ用意する。*/
			EnsureOptionOverlay();
			if (pOptionUI_ == nullptr)
				return;

			/* すでに Start 済みの OptionUI を同フレームで開く。*/
			pOptionUI_->OpenOverlay();
		}


		bool PauseUI::UpdateOption()
		{
			/* 開いていなければポーズメニューを進めてよい。*/
			if (pOptionUI_ == nullptr || !pOptionUI_->IsOpen())
				return false;

			/* 閉じたら待機に戻し、閉じに使った Cancel でポーズまで解除しない。*/
			if (pOptionUI_->IsClose())
			{
				pOptionUI_->CloseOverlay();

				/* Option 閉鎖フレームの MenuCancel を1回捨てる。*/
				consumeMenuCancelOnce_ = true;
				return false;
			}

			/* オプション操作中。*/
			return true;
		}


		void PauseUI::UpdateMenuInput()
		{
			/* KB＋パッドのエッジをまとめて取る。*/
			nsMenuRawInput::PollSimpleMenuEdges(wasW_, wasS_, wasEnter_, wasEscape_,wasPadUp_, wasPadDown_, wasPadA_, wasPadB_,edges_);

			/* 戻る。Option 閉鎖直後の Cancel は1回捨てる。*/
			if (edges_.cancel)
			{
				/* Option 閉鎖直後の Cancel は1回捨てる。*/
				if (consumeMenuCancelOnce_)
					consumeMenuCancelOnce_ = false;
				else
				{
					/* ポーズを閉じるSEを再生する。*/
					PlaySystemSE(enSoundKind_ClosePause);
					/* ポーズを閉じる。*/
					nsSystem::SetGamePaused(false);
				}
			}

			/* 上下。*/
			if (edges_.up && cursor_ > CURSOR_MIN_INDEX)
			{
				/* カーソル移動SEを再生する。*/
				cursor_ -= CURSOR_STEP;
				PlaySystemSE(enSoundKind_MoveCursor);
			}
			if (edges_.down && cursor_ < PAUSE_ENTRY_COUNT - CURSOR_STEP)
			{
				cursor_ += CURSOR_STEP;
				PlaySystemSE(enSoundKind_MoveCursor);
			}

			/* 決定。*/
			if (edges_.enter)
			{
				PlaySystemSE(enSoundKind_Decision);
				DecideCurrent();
			}
		}


		void PauseUI::UpdateMouse()
		{
			/* パッド操作中はマウスホバーで選択を上書きしない。*/
			if (nsInput::InputGuideText::GetActiveDevice() == nsInput::EnActiveInputDevice::Gamepad)
				return;

			/* マウスが無ければキーボード／パッドだけ使う。*/
			if (g_mouse == nullptr)
				return;

			/* ホイールで行を動かす。*/
			const int wheel = g_mouse->GetWheelDelta();
			if (wheel > WHEEL_SCROLL_UP_THRESHOLD && cursor_ > CURSOR_MIN_INDEX)
				cursor_ -= CURSOR_STEP;
			if (wheel < WHEEL_SCROLL_DOWN_THRESHOLD && cursor_ < PAUSE_ENTRY_COUNT - CURSOR_STEP)
				cursor_ += CURSOR_STEP;

			/* カーソル位置（スプライト空間。当たり判定は必ずこちら）。*/
			const Vector2 point = g_mouse->GetSpritePos();

			/* どの行の上に乗っているかを調べる。*/
			int hover = HOVER_NONE;
			for (int i = CURSOR_MIN_INDEX; i < PAUSE_ENTRY_COUNT; i++)
			{
				/* 行の中心座標。*/
				const float y = ROW_TOP_Y - ROW_HEIGHT * static_cast<float>(i);
				const Vector2 rowCenter = { ROW_CENTER_X, y };
				if (nsOptionStyle::IsInside(point, rowCenter, ROW_BAND_SIZE))
				{
					hover = i;
					break;
				}
			}

			/* 乗っている行へカーソルを合わせる。*/
			if (hover != HOVER_NONE)
				cursor_ = hover;

			/* 左クリックした瞬間だけ決定する。*/
			if (!g_mouse->IsTrigger(enMouseButtonLeft))
				return;

			/* 行の上でクリックしたときだけ決定。外は無視。*/
			if (hover != HOVER_NONE)
			{
				PlaySystemSE(enSoundKind_Decision);
				DecideCurrent();
			}
		}


		void PauseUI::PlaySystemSE(int kind)
		{
			/* SEを取得する。*/
			SoundManager::Get().PlaySE(kind);
		}
	}
}
