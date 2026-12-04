#include "stdafx.h"
#include "PauseUI.h"
#include "Src/UI/Option/OptionStyle.h"
#include "Src/UI/Option/OptionUI.h"
#include "Src/System/GamePause.h"

namespace
{
	/**
	 * @brief 
	 * @param key 
	 * @return 
	 */
	bool IsDown(int key)
	{
		return (GetAsyncKeyState(key) & 0x8000) != 0;
	}

	bool IsTrigger(bool now, bool was)
	{
		return now && !was;
	}

	/* 画面全体の暗い幕。*/
	const Vector4 PAUSE_DIM = { 0.0f, 0.0f, 0.0f, 0.7f };

	/* 中央のパネル（Option の暗い地と同じ色味）。*/
	const Vector2 PANEL_CENTER = { 0.0f, 20.0f };
	const Vector2 PANEL_SIZE = { 720.0f, 520.0f };

	const Vector2 TITLE_POS = { 0.0f, 220.0f };
	const float TITLE_SCALE = 1.0f;

	/* タイトル下の区切り線（Option のタブ下線と同じ発想）。*/
	const Vector2 LINE_CENTER = { 0.0f, 175.0f };
	const Vector2 LINE_SIZE = { 560.0f, 4.0f };

	const float ROW_TOP_Y = 80.0f;
	const float ROW_HEIGHT = 70.0f;
	const Vector2 ROW_BAND_SIZE = { 560.0f, 56.0f };	//! 選択中の帯。
	const Vector2 ROW_IDLE_SIZE = { 560.0f, 56.0f };	//! 非選択の地。
	const float LABEL_SCALE = 0.7f;

	const Vector2 GUIDE_POS = { 0.0f, -220.0f };
	const float GUIDE_SCALE = 0.4f;
	const wchar_t* GUIDE_TEXT = L"Esc 戻る   W/S 選択   Enter 決定";
}


namespace nsApp
{
	namespace nsUI
	{
		PauseUI::~PauseUI()
		{
			if (pOptionUI_ != nullptr)
			{
				DeleteGO(pOptionUI_);
				pOptionUI_ = nullptr;
			}
		}

		bool PauseUI::Start()
		{
			canvas_.Start();

			/* 開いた瞬間の押しっぱなしを、新しい入力にしない。*/
			wasW_ = IsDown('W') || IsDown(VK_UP);
			wasS_ = IsDown('S') || IsDown(VK_DOWN);
			wasEnter_ = IsDown(VK_RETURN);
			wasEscape_ = IsDown(VK_ESCAPE);
			return true;
		}

		void PauseUI::Update()
		{
			/* ポーズ中だけ更新する。*/
			const bool nowPaused = nsSystem::IsGamePaused() && !nsSystem::IsCinematicActive();

			/* 今フレームからポーズに入ったなら、開くに使った Esc ですぐ閉じない。*/
			if (nowPaused && !visible_)
			{
				wasW_ = IsDown('W') || IsDown(VK_UP);
				wasS_ = IsDown('S') || IsDown(VK_DOWN);
				wasEnter_ = IsDown(VK_RETURN);
				wasEscape_ = true;
				cursor_ = 0;
			}

			/* ポーズ中だけ表示する。*/
			visible_ = nowPaused;
			if (!visible_)
				return;

			/* オプション中はポーズメニューの入力を止める。*/
			if (UpdateOption())
				return;


			/* キーボードとマウスの入力を処理する。*/
			UpdateKeyboard();
			UpdateMouse();
		}


		void PauseUI::Render(RenderContext& rc)
		{
			if (!visible_)
				return;

			/* オプション中はポーズメニューを隠す（OptionUI 側が描く）。*/
			if (pOptionUI_ != nullptr)
				return;

			/* ポーズメニューを描画する。*/
			canvas_.Begin();

			/* 画面全体の暗い幕。*/
			canvas_.DrawBox({ 0.0f, 0.0f },{ static_cast<float>(FRAME_BUFFER_W), static_cast<float>(FRAME_BUFFER_H) },PAUSE_DIM);

			/* 中央パネル（Option の項目地と同じ IDLE）。*/
			canvas_.DrawBox(PANEL_CENTER, PANEL_SIZE, nsOptionStyle::IDLE_COLOR);

			/* 見出しと区切り線。*/
			canvas_.DrawString(rc, L"PAUSE", TITLE_POS, TITLE_SCALE, nsOptionStyle::TEXT_LIGHT, TextAlign::Center);
			canvas_.DrawBox(LINE_CENTER, LINE_SIZE, nsOptionStyle::LINE_COLOR);

			/* メニュー行。選中は明るい帯、それ以外は少し暗い地。*/
			for (int i = 0; i < PAUSE_ENTRY_COUNT; i++)
			{
				/* 行の中心 Y 座標。*/
				const float y = ROW_TOP_Y - ROW_HEIGHT * static_cast<float>(i);
				const bool selected = (i == cursor_);

				/* 選択中は明るい帯、非選択は少し暗い地。*/
				if (selected)
					canvas_.DrawBox({ 0.0f, y }, ROW_BAND_SIZE, nsOptionStyle::SELECT_COLOR);
				else
					canvas_.DrawBox({ 0.0f, y }, ROW_IDLE_SIZE, nsOptionStyle::GAUGE_BACK_COLOR);

				/* 行のラベル。選択中は濃い文字、非選択は薄い文字。*/
				const Vector4 color = selected ? nsOptionStyle::TEXT_DARK : nsOptionStyle::TEXT_LIGHT;
				canvas_.DrawString(rc, PAUSE_ENTRIES[i].label, { 0.0f, y }, LABEL_SCALE, color, TextAlign::Center);
			}

			/* 操作ガイド。*/
			canvas_.DrawString(rc, GUIDE_TEXT, GUIDE_POS, GUIDE_SCALE, nsOptionStyle::TEXT_LIGHT, TextAlign::Center);
		}

		EnPauseCommand PauseUI::PopCommand()
		{
			/* 保留中のコマンドを返す。返したら保留は解除する。*/
			const EnPauseCommand command = pending_;
			pending_ = EnPauseCommand::None;
			return command;
		}


		void PauseUI::DecideCurrent()
		{
			/* カーソルが範囲外なら何もしない。*/
			if (cursor_ < 0 || cursor_ >= PAUSE_ENTRY_COUNT)
				return;

			/* 決定したコマンドを保留する。*/
			const EnPauseCommand command = PAUSE_ENTRIES[cursor_].command;
			if (command == EnPauseCommand::Resume)
			{
				nsSystem::SetGamePaused(false);
				return;
			}
			if (command == EnPauseCommand::Option)
			{
				OpenOption();
				return;
			}

			/* タイトルへ戻る。*/
			pending_ = command;
		}


		void PauseUI::OpenOption()
		{
			/* すでに開いているなら何もしない。*/
			if (pOptionUI_ != nullptr)
				return;

			/* OptionUI を作る。*/
			pOptionUI_ = NewGO<OptionUI>(1, "option");
		}


		bool PauseUI::UpdateOption()
		{
			/* OptionUI が開いていなければ何もしない。*/
			if (pOptionUI_ == nullptr)
				return false;

			/* OptionUI が閉じたら破棄する。閉じたフレームの Esc でポーズまで解除しない。*/
			if (pOptionUI_->IsClose())
			{
				DeleteGO(pOptionUI_);
				pOptionUI_ = nullptr;

				/* 閉じたフレームの Escape でポーズまで解除しない。*/
				wasEscape_ = true;
				return false;
			}
			return true;
		}


		void PauseUI::UpdateKeyboard()
		{
			/* キーの押しっぱなしを判定する。*/
			const bool w = IsDown('W') || IsDown(VK_UP);
			const bool s = IsDown('S') || IsDown(VK_DOWN);
			const bool enter = IsDown(VK_RETURN);
			const bool escape = IsDown(VK_ESCAPE);

			/* 押した瞬間だけ反応する。*/
			if (IsTrigger(escape, wasEscape_))
				nsSystem::SetGamePaused(false);

			/* 上下でカーソルを動かす。範囲外には行かない。*/
			if (IsTrigger(w, wasW_) && cursor_ > 0)
				cursor_--;

			/* 下も同様。*/
			if (IsTrigger(s, wasS_) && cursor_ < PAUSE_ENTRY_COUNT - 1)
				cursor_++;

			/* 決定したらコマンドを保留する。*/
			if (IsTrigger(enter, wasEnter_))
				DecideCurrent();

			/* 次のフレームのために、前回の押しっぱなしを覚えておく。*/
			wasW_ = w;
			wasS_ = s;
			wasEnter_ = enter;
			wasEscape_ = escape;
		}


		void PauseUI::UpdateMouse()
		{
			/* マウスが無ければ何もしない。*/
			if (g_mouse == nullptr)
				return;

			/* ホイールで行を動かす。*/
			const int wheel = g_mouse->GetWheelDelta();
			if (wheel > 0 && cursor_ > 0)
				cursor_--;
			if (wheel < 0 && cursor_ < PAUSE_ENTRY_COUNT - 1)
				cursor_++;

			/* カーソル位置(スプライト空間。当たり判定は必ずこちら)。*/
			const Vector2 point = g_mouse->GetSpritePos();

			/* どの行の上に乗っているかを調べる。*/
			int hover = -1;
			for (int i = 0; i < PAUSE_ENTRY_COUNT; i++)
			{
				const float y = ROW_TOP_Y - ROW_HEIGHT * static_cast<float>(i);
				if (nsOptionStyle::IsInside(point, { 0.0f, y }, ROW_BAND_SIZE))
				{
					hover = i;
					break;
				}
			}

			/* 乗っている行へカーソルを合わせる。*/
			if (hover >= 0)
				cursor_ = hover;

			/* 左クリックした瞬間だけ決定する。*/
			if (!g_mouse->IsTrigger(enMouseButtonLeft))
				return;

			/* 行の上でクリックしたときだけ決定。外は無視。*/
			if (hover >= 0)
				DecideCurrent();
		}
	}
}
