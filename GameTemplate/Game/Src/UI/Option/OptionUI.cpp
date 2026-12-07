#include "stdafx.h"
#include "Src/System/GamePause.h"
#include "OptionUI.h"
#include "OptionStyle.h"
#include "Src/UI/KeyConfig/KeyConfigUI.h"
#include "Src/Input/CursorLocker/InputMapper.h"
#include "Src/Input/MenuRawInput.h"
#include "Src/UI/Gamepad/PadConfigUI.h"
#include "Src/Sound/SoundManager.h"

namespace
{
	using namespace nsApp::nsUI::nsMenuRawInput;

	/* --- 生成 --- */
	constexpr int KEY_CONFIG_GO_PRIORITY = 1; //! KeyConfigUI の NewGO 優先度。

	/* --- カーソル／タブ --- */
	constexpr int CURSOR_MIN_INDEX = 0; //! 先頭行インデックス。
	constexpr int CURSOR_STEP = 1; //! 1回の上下移動量。
	constexpr int TAB_STEP_PREV = -1; //! タブを1つ戻すときの差分。
	constexpr int TAB_STEP_NEXT = 1; //! タブを1つ進めるときの差分。

	/* --- 値の刻み --- */
	constexpr int STEP_LEFT = -1; //! 値を左へ1刻み。
	constexpr int STEP_RIGHT = 1; //! 値を右へ1刻み。

	/* --- マウスホイール --- */
	constexpr int WHEEL_SCROLL_UP_THRESHOLD = 0; //! これより大きければ奥回転。
	constexpr int WHEEL_SCROLL_DOWN_THRESHOLD = 0; //! これより小さければ手前回転。

	/* --- ヒット判定 --- */
	constexpr int HIT_NONE = -1; //! 行／タブに当たっていない。
	constexpr int HIT_ARROW_NONE = 0; //! 矢印に当たっていない。

	/* --- 画面座標 --- */
	constexpr float ORIGIN_X = 0.0f; //! 画面中央 X（スプライト空間）。
	constexpr float ORIGIN_Y = 0.0f; //! 画面中央 Y（スプライト空間）。

	constexpr float HOLD_STEP_FIRST_DELAY = 0.35f; //! 押し始めから連打開始までの秒。
	constexpr float HOLD_STEP_REPEAT = 0.05f; //! 連打の間隔（秒）。
}


namespace nsApp
{
	namespace nsUI
	{
		OptionUI::~OptionUI()
		{
			/* キー設定が開いたままなら破棄する。*/
			if (pKeyConfig_ != nullptr)
			{
				DeleteGO(pKeyConfig_);
				pKeyConfig_ = nullptr;
			}

			/* コントローラー設定が開いたままなら破棄する。*/
			if (pPadConfig_ != nullptr)
			{
				DeleteGO(pPadConfig_);
				pPadConfig_ = nullptr;
			}
		}


		bool OptionUI::Start()
		{
			/* 枠と文字の準備。*/
			canvas_.Start();
			FillRows();

			/* 開放直後に押されている入力。*/
			wasW_ = nsMenuRawInput::IsKeyDown('W') || nsMenuRawInput::IsKeyDown(VK_UP);
			wasS_ = nsMenuRawInput::IsKeyDown('S') || nsMenuRawInput::IsKeyDown(VK_DOWN);
			wasA_ = nsMenuRawInput::IsKeyDown('A') || nsMenuRawInput::IsKeyDown(VK_LEFT);
			wasD_ = nsMenuRawInput::IsKeyDown('D') || nsMenuRawInput::IsKeyDown(VK_RIGHT);
			wasQ_ = nsMenuRawInput::IsKeyDown('Q');
			wasE_ = nsMenuRawInput::IsKeyDown('E');
			wasR_ = nsMenuRawInput::IsKeyDown('R');
			wasEnter_ = nsMenuRawInput::IsKeyDown(VK_RETURN);
			wasEscape_ = nsMenuRawInput::IsKeyDown(VK_ESCAPE);

			/* 開放直後に押されているパッド入力。*/
			bool stickUp = false;
			bool stickDown = false;
			bool stickLeft = false;
			bool stickRight = false;
			nsMenuRawInput::ReadPadStickMenu(stickUp, stickDown, stickLeft, stickRight);

			/* パッドの押下状態を記録する。*/
			wasPadUp_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonUp) || stickUp;
			wasPadDown_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonDown) || stickDown;
			wasPadLeft_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonLeft) || stickLeft;
			wasPadRight_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonRight) || stickRight;
			wasPadA_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonA);
			wasPadB_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonB);
			wasPadLB_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonLB1);
			wasPadRB_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonRB1);
			wasPadY_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonY);

			return true;
		}


		void OptionUI::Update()
		{
			/* 画面の更新前に、行の内容を最新にする。*/
			FillRows();

			/* キー設定が開いているあいだは、設定画面の入力を止める。*/
			if (UpdateKeyConfig())
				return;
			if (UpdatePadConfig())
				return;


			/* 論理入力（KB/パッド）→ マウスの順。*/
			UpdateMenuInput();
			UpdateMouse();
		}


		void OptionUI::Render(RenderContext& rc)
		{
			/* キー設定が開いているあいだは、設定画面の描画を止める。*/
			if (pKeyConfig_ != nullptr || pPadConfig_ != nullptr)
				return;

			/* 描画直前にも行を最新にする。*/
			FillRows();

			canvas_.Begin();

			/* 画面全体の暗い膜。*/
			const Vector2 screenCenter = { ORIGIN_X, ORIGIN_Y };
			const Vector2 screenSize = { static_cast<float>(FRAME_BUFFER_W), static_cast<float>(FRAME_BUFFER_H) };
			canvas_.DrawBox(screenCenter, screenSize, nsOptionStyle::DIM_COLOR);

			/* タブと行。*/
			tabBar_.Draw(rc, canvas_, tab_);
			rowList_.Draw(rc, canvas_, model_, rows_, rowCount_, top_, cursor_);

			/* 選択中の説明と操作ガイド。*/
			const OptionEntry* selected = nullptr;
			if (cursor_ >= CURSOR_MIN_INDEX && cursor_ < rowCount_)
				selected = rows_[cursor_];
			footer_.Draw(rc, canvas_, selected);
		}


		void OptionUI::FillRows()
		{
			rowCount_ = CURSOR_MIN_INDEX;
			for (int index = 0; index < OPTION_ENTRY_COUNT; index++)
			{
				/* 今のタブ以外は飛ばす。*/
				const auto& entry = OPTION_ENTRIES[index]; // 表示対象かを調べる設定行。
				const bool bGameplayLocked = entry.category == nsData::SettingCategory::Gameplay && nsSystem::IsGamePaused(); // プレイ中に変更できない項目か。
				if (entry.tab != tab_ || bGameplayLocked)
					continue;

				/* 上限を超えたら打ち切る。*/
				if (rowCount_ >= MAX_TAB_ROWS)
					break;

				rows_[rowCount_] = &OPTION_ENTRIES[index];
				rowCount_++;
			}
			ClampCursor();
		}


		void OptionUI::ClampCursor()
		{
			/* 行が無ければ先頭に固定する。*/
			if (rowCount_ <= CURSOR_MIN_INDEX)
			{
				cursor_ = CURSOR_MIN_INDEX;
				top_ = CURSOR_MIN_INDEX;
				return;
			}

			/* カーソルを行数の範囲に収める。*/
			if (cursor_ >= rowCount_)
				cursor_ = rowCount_ - CURSOR_STEP;
			if (cursor_ < CURSOR_MIN_INDEX)
				cursor_ = CURSOR_MIN_INDEX;

			/* 選んでいる行が画面外に出ないように top_ を動かす。*/
			if (cursor_ < top_)
				top_ = cursor_;
			if (cursor_ >= top_ + OptionRowList::MAX_VISIBLE)
				top_ = cursor_ - OptionRowList::MAX_VISIBLE + CURSOR_STEP;
		}


		void OptionUI::ChangeTab(OptionTab tab)
		{
			tab_ = tab;
			cursor_ = CURSOR_MIN_INDEX;
			top_ = CURSOR_MIN_INDEX;
			FillRows();
		}


		void OptionUI::StepCurrent(int direction)
		{
			if (cursor_ < CURSOR_MIN_INDEX || cursor_ >= rowCount_)
				return;

			model_.Step(*rows_[cursor_], direction);
		}


		void OptionUI::OpenKeyConfig()
		{
			/* すでに開いているなら何もしない。*/
			if (pKeyConfig_ != nullptr)
				return;

			pKeyConfig_ = NewGO<KeyConfigUI>(KEY_CONFIG_GO_PRIORITY, "keyConfig");
		}


		void OptionUI::OpenPadConfig()
		{
			/* すでに開いているなら何もしない。*/
			if (pPadConfig_ != nullptr)
				return;

			/* コントローラー設定を開く。*/
			pPadConfig_ = NewGO<PadConfigUI>(KEY_CONFIG_GO_PRIORITY, "padConfig");
		}


		bool OptionUI::UpdatePadConfig()
		{
			/* 開いていなければ本体入力を進めてよい。*/
			if (pPadConfig_ == nullptr)
				return false;

			/* 閉じたら破棄し、閉じに使った Cancel で Option まで閉じない。*/
			if (pPadConfig_->IsClose())
			{
				/* コントローラー設定を破棄する。*/
				DeleteGO(pPadConfig_);
				pPadConfig_ = nullptr;

				/* 閉じた B で Option まで閉じない。*/
				consumeMenuCancelOnce_ = true;
				return false;
			}

			return true;
		}


		bool OptionUI::UpdateKeyConfig()
		{
			/* 開いていなければ本体入力を進めてよい。*/
			if (pKeyConfig_ == nullptr)
				return false;

			/* 閉じたら破棄し、閉じに使った Cancel で Option まで閉じない。*/
			if (pKeyConfig_->IsClose())
			{
				DeleteGO(pKeyConfig_);
				pKeyConfig_ = nullptr;
				consumeMenuCancelOnce_ = true;
				return false;
			}

			/* キー設定操作中。*/
			return true;
		}


		void OptionUI::UpdateMenuInput()
		{
			/* --- キーボード --- */
			const bool keyUp = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown('W') || nsMenuRawInput::IsKeyDown(VK_UP), wasW_);
			const bool keyDown = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown('S') || nsMenuRawInput::IsKeyDown(VK_DOWN), wasS_);
			const bool keyLeft = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown('A') || nsMenuRawInput::IsKeyDown(VK_LEFT), wasA_);
			const bool keyRight = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown('D') || nsMenuRawInput::IsKeyDown(VK_RIGHT), wasD_);
			const bool keyPrevTab = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown('Q'), wasQ_);
			const bool keyNextTab = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown('E'), wasE_);
			const bool keyReset = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown('R'), wasR_);
			const bool keyEnter = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown(VK_RETURN), wasEnter_);
			const bool keyEsc = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown(VK_ESCAPE), wasEscape_);

			/* --- パッド（生）＋スティック --- */
			bool stickUp = false;
			bool stickDown = false;
			bool stickLeft = false;
			bool stickRight = false;
			nsMenuRawInput::ReadPadStickMenu(stickUp, stickDown, stickLeft, stickRight);

			/* パッドの押下状態を記録する。*/
			const bool padUp = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonUp) || stickUp, wasPadUp_);
			const bool padDown = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonDown) || stickDown, wasPadDown_);
			const bool padLeft = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonLeft) || stickLeft, wasPadLeft_);
			const bool padRight = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonRight) || stickRight, wasPadRight_);
			const bool padPrevTab = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonLB1), wasPadLB_);
			const bool padNextTab = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonRB1), wasPadRB_);
			const bool padReset = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonY), wasPadY_);
			const bool padConfirm = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonA), wasPadA_);
			const bool padCancel = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonB), wasPadB_);

			/* 戻る。*/
			if (keyEsc || padCancel)
			{
				/* キー設定画面とオプション画面を同時に閉じないようにする。*/
				if (consumeMenuCancelOnce_)
					consumeMenuCancelOnce_ = false;
				else
				{
					/* 設定を保存して閉じる。*/
					PlaySystemSE(enSoundKind_BackMenu);
					nsData::GraphicsSetting::Get().Save();
					close_ = true;
				}
			}

			/* 上下で行移動。*/
			if ((keyUp || padUp) && cursor_ > CURSOR_MIN_INDEX)
			{
				/* 上下移動量は CURSOR_STEP。*/
				cursor_ -= CURSOR_STEP;
				ClampCursor();
				PlaySystemSE(enSoundKind_MoveCursor);
			}
			if ((keyDown || padDown) && cursor_ < rowCount_ - CURSOR_STEP)
			{
				/* 上下移動量は CURSOR_STEP。*/
				cursor_ += CURSOR_STEP;
				ClampCursor();
				PlaySystemSE(enSoundKind_MoveCursor);
			}

			 /* 今フレームも左右が押されているか（リピート判定用。エッジではない）。*/
			const bool leftDown = nsMenuRawInput::IsKeyDown('A') || nsMenuRawInput::IsKeyDown(VK_LEFT) || nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonLeft) || stickLeft;
			const bool rightDown = nsMenuRawInput::IsKeyDown('D') || nsMenuRawInput::IsKeyDown(VK_RIGHT) || nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonRight) || stickRight;

			/* 今の行がゲージかどうか。*/
			const OptionEntry* cur = nullptr;
			if (cursor_ >= CURSOR_MIN_INDEX && cursor_ < rowCount_)
				cur = rows_[cursor_];
			const bool isGauge = (cur != nullptr && cur->type == OptionRowType::Gauge);

			/* 押した瞬間の方向。keyLeft/padLeft はエッジ。*/
			int stepDir = 0;
			if (keyLeft || padLeft)
				stepDir = STEP_LEFT;
			else if (keyRight || padRight)
				stepDir = STEP_RIGHT;

			if (stepDir != 0)
			{
				/* 押した瞬間：必ず1ノッチ動かす。*/
				StepCurrent(stepDir);
				PlaySystemSE(enSoundKind_Reset);

				if (isGauge)
				{
					/* ゲージなら、このあとの押しっぱなし連打を予約する。*/
					holdStepDir_ = stepDir;
					holdStepTimer_ = HOLD_STEP_FIRST_DELAY;
				}
				else
				{
					/* Choice は連打しない。*/
					holdStepDir_ = 0;
					holdStepTimer_ = 0.0f;
				}
			}
			else if (isGauge && holdStepDir_ != 0)
			{
				/* ゲージを押しっぱなし中。*/
				const bool stillHeld =
					(holdStepDir_ < 0 && leftDown) || (holdStepDir_ > 0 && rightDown);

				if (!stillHeld)
				{
					/* 離したら連打を止める。*/
					holdStepDir_ = 0;
					holdStepTimer_ = 0.0f;
				}
				else
				{
					/* 初回ディレイ／間隔が切れたら、また1ノッチ。*/
					holdStepTimer_ -= g_gameTime->GetFrameDeltaTime();
					while (holdStepTimer_ <= 0.0f)
					{
						StepCurrent(holdStepDir_);
						holdStepTimer_ += HOLD_STEP_REPEAT;
						/* 連打中はSEを鳴らさない（耳障り防止）。*/
					}
				}
			}
			else
			{


				
				
				/* 左右入力なし。連打状態を捨てる。*/
				holdStepDir_ = 0;
				holdStepTimer_ = 0.0f;
			}
			/* タブ切替（既存 API: ChangeTab(OptionTab)）。*/
			if (keyPrevTab || padPrevTab)
			{
				/* タブを1つ戻す。*/
				const int now = static_cast<int>(tab_);
				const int count = static_cast<int>(OptionTab::Count);
				ChangeTab(static_cast<OptionTab>((now + count + TAB_STEP_PREV) % count));
				PlaySystemSE(enSoundKind_MoveCursor);
			}
			if (keyNextTab || padNextTab)
			{
				/* タブを1つ進める。*/
				const int now = static_cast<int>(tab_);
				const int count = static_cast<int>(OptionTab::Count);
				ChangeTab(static_cast<OptionTab>((now + count + TAB_STEP_NEXT) % count));
				PlaySystemSE(enSoundKind_MoveCursor);
			}

			/* 初期化（キーボード R / パッド Y）。今の行だけ。*/
			if ((keyReset || padReset) && cursor_ >= CURSOR_MIN_INDEX && cursor_ < rowCount_)
			{
				/* 今の行の値を初期化する。*/
				model_.Reset(*rows_[cursor_]);
				PlaySystemSE(enSoundKind_Reset);
			}

			/* 決定。Command の KeyConfig なら開く（マウスと同じ）。*/
			if ((keyEnter || padConfirm) && cursor_ >= CURSOR_MIN_INDEX && cursor_ < rowCount_)
			{
				/* 今の行が Command でなければ何もしない。*/
				const OptionEntry& entry = *rows_[cursor_];
				if (entry.type != OptionRowType::Command)
					return; /* または何もしない。関数が void なら return せずスキップ。*/

				/* Command の種類を調べる。KeyConfig なら開く。*/
				const OptionCommand command = static_cast<OptionCommand>(entry.item);

				/* 同じ行をもう一度クリック。Choice は1つ進め、コマンドは開く。*/
				if (entry.type != OptionRowType::Command)
					return;

				/* Command の種類を調べる。KeyConfig なら開く。*/
				if (command == OptionCommand::KeyConfig)
				{
					OpenKeyConfig();
					PlaySystemSE(enSoundKind_Decision);
				}
				else if (command == OptionCommand::PadConfig)
				{
					OpenPadConfig();
					PlaySystemSE(enSoundKind_Decision);

				}
			}
		}


		void OptionUI::UpdateMouse()
		{
			/* マウスが無ければキーボード／パッドだけ使う。*/
			if (g_mouse == nullptr)
				return;

			/* ホイールで行を動かす。*/
			const int wheel = g_mouse->GetWheelDelta();
			if (wheel > WHEEL_SCROLL_UP_THRESHOLD && cursor_ > CURSOR_MIN_INDEX)
			{
				cursor_ -= CURSOR_STEP;
				ClampCursor();
			}
			if (wheel < WHEEL_SCROLL_DOWN_THRESHOLD && cursor_ < rowCount_ - CURSOR_STEP)
			{
				cursor_ += CURSOR_STEP;
				ClampCursor();
			}

			/* 左クリックした瞬間だけ以降を処理する。*/
			if (!g_mouse->IsTrigger(enMouseButtonLeft))
				return;

			const Vector2 point = g_mouse->GetSpritePos();

			/* タブ本体のクリック。*/
			const int tab = tabBar_.HitTab(point);
			if (tab >= CURSOR_MIN_INDEX)
			{
				ChangeTab(static_cast<OptionTab>(tab));
				return;
			}

			/* タブ左右矢印。*/
			const int tabArrow = tabBar_.HitArrow(point);
			if (tabArrow != HIT_ARROW_NONE)
			{
				const int now = static_cast<int>(tab_);
				const int count = static_cast<int>(OptionTab::Count);
				ChangeTab(static_cast<OptionTab>((now + count + tabArrow) % count));
				return;
			}

			/* 行の左右矢印（値変更）。*/
			const int rowArrow = rowList_.HitArrow(point, top_, cursor_);
			if (rowArrow != HIT_ARROW_NONE)
			{
				StepCurrent(rowArrow);
				return;
			}

			/* 行そのもの。*/
			const int row = rowList_.HitRow(point, rowCount_, top_);
			if (row == HIT_NONE || row < CURSOR_MIN_INDEX)
				return;

			/* 別の行なら選択だけ移す。*/
			if (row != cursor_)
			{
				cursor_ = row;
				ClampCursor();
				return;
			}

			/* 同じ行をもう一度クリック。Choice は1つ進め、KeyConfig コマンドは開く。*/
			const OptionEntry& entry = *rows_[cursor_];
			if (entry.type == OptionRowType::Choice)
			{
				StepCurrent(STEP_RIGHT);
				return;
			}

			/* Command でなければ何もしない。*/
			if (entry.type != OptionRowType::Command)
				return;

			/* Command の種類を調べる。KeyConfig なら開く。*/
			const OptionCommand command = static_cast<OptionCommand>(entry.item);
			if (command == OptionCommand::KeyConfig)
				OpenKeyConfig();
			else if (command == OptionCommand::PadConfig)
				OpenPadConfig();
		}


		void OptionUI::PlaySystemSE(int kind)
		{
			/* SEを取得する。*/
			SoundManager::Get().PlaySE(kind);
		}
	}
}