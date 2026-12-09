#include "stdafx.h"
#include "Src/System/GamePause.h"
#include "OptionUI.h"
#include "OptionStyle.h"
#include "Src/UI/KeyConfig/KeyConfigUI.h"
#include "Src/Input/MenuRawInput.h"
#include "Src/UI/Gamepad/PadConfigUI.h"
#include "Src/Sound/SoundManager.h"
#include "Src/UI/Title/TitleShared.h"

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

	constexpr float HOLD_STEP_FIRST_DELAY = 0.15f; //! 押し始めから連打開始までの秒。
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

			/* Pause の NewGO 経路は最初から開いている。Title オーバーレイは PrepareAsOverlay 後に Open。*/
			if (bIsOpen_)
			{
				HideTitleStage();
				SeedWasFromCurrent();
			}

			return true;
		}


		void OptionUI::PrepareAsOverlay()
		{
			/* Title/Menu 事前生成。表示・入力は OpenOverlay まで止める。*/
			bIsOpen_ = false;
			close_ = false;
		}


		void OptionUI::OpenOverlay()
		{
			/* すでに開いていれば種まきだけやり直す。*/
			bIsOpen_ = true;
			close_ = false;
			holdStepDir_ = 0;
			holdStepTimer_ = 0.0f;
			holdCursorDir_ = 0;
			holdCursorTimer_ = 0.0f;
			HideTitleStage();
			SeedWasFromCurrent();
			FillRows();
		}


		void OptionUI::CloseOverlay()
		{
			/* 破棄せず待機に戻す。*/
			bIsOpen_ = false;
			close_ = false;
			holdStepDir_ = 0;
			holdStepTimer_ = 0.0f;
			holdCursorDir_ = 0;
			holdCursorTimer_ = 0.0f;
		}


		void OptionUI::SeedWasFromCurrent()
		{
			/* 開放直後に押されているキーボード。*/
			wasW_ = nsMenuRawInput::IsKeyDown('W') || nsMenuRawInput::IsKeyDown(VK_UP);
			wasS_ = nsMenuRawInput::IsKeyDown('S') || nsMenuRawInput::IsKeyDown(VK_DOWN);
			wasA_ = nsMenuRawInput::IsKeyDown('A') || nsMenuRawInput::IsKeyDown(VK_LEFT);
			wasD_ = nsMenuRawInput::IsKeyDown('D') || nsMenuRawInput::IsKeyDown(VK_RIGHT);
			wasQ_ = nsMenuRawInput::IsKeyDown('Q');
			wasE_ = nsMenuRawInput::IsKeyDown('E');
			wasR_ = nsMenuRawInput::IsKeyDown('R');
			wasEnter_ = nsMenuRawInput::IsKeyDown(VK_RETURN);
			wasEscape_ = nsMenuRawInput::IsKeyDown(VK_ESCAPE);

			/* 開放直後に押されているパッド。*/
			bool stickUp = false;
			bool stickDown = false;
			bool stickLeft = false;
			bool stickRight = false;
			nsMenuRawInput::ReadPadStickMenu(stickUp, stickDown, stickLeft, stickRight);

			wasPadUp_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonUp) || stickUp;
			wasPadDown_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonDown) || stickDown;
			wasPadLeft_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonLeft) || stickLeft;
			wasPadRight_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonRight) || stickRight;
			wasPadA_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonA);
			wasPadB_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonB);
			wasPadLB_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonLB1);
			wasPadRB_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonRB1);
			wasPadY_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonY);
		}


		void OptionUI::HideTitleStage()
		{
			/* オプション中は立ち絵を出さない。*/
			nsUI::TitleStage* pStage = FindGO<nsUI::TitleStage>(nsUI::nsTitleShared::GO_NAME_TITLE_STAGE);
			if (pStage != nullptr)
				pStage->SetVisible(false);
		}


		void OptionUI::Update()
		{
			/* オーバーレイ待機中は何もしない。*/
			if (!bIsOpen_)
				return;

			/* 毎フレーム立ち絵を隠し直す（他が SetVisible(true) しても戻す）。*/
			HideTitleStage();

			/* 今のタブの行を集める（描画では呼ばない）。*/
			FillRows();

			/* サブ UI 中も was だけ追従（Title と同じ。閉じた直後の sticky を防ぐ）。*/
			if (UpdateKeyConfig())
			{
				UpdateMenuInput(false);
				return;
			}
			if (UpdatePadConfig())
			{
				UpdateMenuInput(false);
				return;
			}

			/* 論理入力（KB/パッド）→ マウスの順。*/
			UpdateMenuInput(true);
			UpdateMouse();
		}


		void OptionUI::Render(RenderContext& rc)
		{
			/* 閉じている、またはキー設定中は描かない。*/
			if (!bIsOpen_ || pKeyConfig_ != nullptr || pPadConfig_ != nullptr)
				return;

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


		void OptionUI::UpdateMenuInput(bool bApplyActions)
		{
			/* 上下・決定・戻るは Pause / Title と同じ PollSimple（KB とパッドの was を分ける）。*/
			MenuEdge edges;
			nsMenuRawInput::PollSimpleMenuEdges(wasW_, wasS_, wasEnter_, wasEscape_, wasPadUp_, wasPadDown_, wasPadA_, wasPadB_, edges);

			/* 左右・タブ・Reset 用にスティックを読む（PollSimple とは別 was）。*/
			bool stickUp = false;
			bool stickDown = false;
			bool stickLeft = false;
			bool stickRight = false;
			nsMenuRawInput::ReadPadStickMenu(stickUp, stickDown, stickLeft, stickRight);

			const bool keyLeft = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown('A') || nsMenuRawInput::IsKeyDown(VK_LEFT), wasA_);
			const bool keyRight = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown('D') || nsMenuRawInput::IsKeyDown(VK_RIGHT), wasD_);
			const bool keyPrevTab = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown('Q'), wasQ_);
			const bool keyNextTab = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown('E'), wasE_);
			const bool keyReset = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsKeyDown('R'), wasR_);
			const bool padLeft = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonLeft) || stickLeft, wasPadLeft_);
			const bool padRight = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonRight) || stickRight, wasPadRight_);
			const bool padPrevTab = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonLB1), wasPadLB_);
			const bool padNextTab = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonRB1), wasPadRB_);
			const bool padReset = nsMenuRawInput::IsKeyTrigger(nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonY), wasPadY_);

			/* サブ UI 中は was 更新だけ（アクションは取らない）。*/
			if (!bApplyActions)
				return;

			/* 戻る。KeyConfig 閉鎖直後の Cancel は1回捨てる。*/
			if (edges.cancel)
			{
				if (consumeMenuCancelOnce_)
					consumeMenuCancelOnce_ = false;
				else
				{
					PlaySystemSE(enSoundKind_BackMenu);
					nsData::GraphicsSetting::Get().Save();
					close_ = true;
				}
			}

			/* 今フレームも上下左右が押されているか（リピート判定用。エッジではない）。*/
			const bool upDown = nsMenuRawInput::IsKeyDown('W') || nsMenuRawInput::IsKeyDown(VK_UP) || nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonUp) || stickUp;
			const bool downDown = nsMenuRawInput::IsKeyDown('S') || nsMenuRawInput::IsKeyDown(VK_DOWN) || nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonDown) || stickDown;
			const bool leftDown = nsMenuRawInput::IsKeyDown('A') || nsMenuRawInput::IsKeyDown(VK_LEFT) || nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonLeft) || stickLeft;
			const bool rightDown = nsMenuRawInput::IsKeyDown('D') || nsMenuRawInput::IsKeyDown(VK_RIGHT) || nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonRight) || stickRight;

			/* 上下で行移動（押した瞬間＋押しっぱなし連打）。*/
			int cursorDir = 0;
			if (edges.up)
				cursorDir = -CURSOR_STEP;
			else if (edges.down)
				cursorDir = CURSOR_STEP;

			if (cursorDir != 0)
			{
				cursor_ += cursorDir;
				ClampCursor();
				PlaySystemSE(enSoundKind_MoveCursor);
				holdCursorDir_ = cursorDir;
				holdCursorTimer_ = HOLD_STEP_FIRST_DELAY;
			}
			else if (holdCursorDir_ != 0)
			{
				const bool stillHeld = (holdCursorDir_ < 0 && upDown) || (holdCursorDir_ > 0 && downDown);
				if (!stillHeld)
				{
					holdCursorDir_ = 0;
					holdCursorTimer_ = 0.0f;
				}
				else
				{
					holdCursorTimer_ -= g_gameTime->GetFrameDeltaTime();
					while (holdCursorTimer_ <= 0.0f)
					{
						const int next = cursor_ + holdCursorDir_;
						if (next < CURSOR_MIN_INDEX || next >= rowCount_)
						{
							holdCursorDir_ = 0;
							holdCursorTimer_ = 0.0f;
							break;
						}
						cursor_ = next;
						ClampCursor();
						holdCursorTimer_ += HOLD_STEP_REPEAT;
					}
				}
			}

			/* 今の行がゲージかどうか。*/
			const OptionEntry* cur = nullptr;
			if (cursor_ >= CURSOR_MIN_INDEX && cursor_ < rowCount_)
				cur = rows_[cursor_];
			const bool isGauge = (cur != nullptr && cur->type == OptionRowType::Gauge);

			/* 押した瞬間の左右方向。*/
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
				const bool stillHeld = (holdStepDir_ < 0 && leftDown) || (holdStepDir_ > 0 && rightDown);
				if (!stillHeld)
				{
					holdStepDir_ = 0;
					holdStepTimer_ = 0.0f;
				}
				else
				{
					/* 初回ディレイ／間隔が切れたら、また1ノッチ。連打中は SE なし。*/
					holdStepTimer_ -= g_gameTime->GetFrameDeltaTime();
					while (holdStepTimer_ <= 0.0f)
					{
						StepCurrent(holdStepDir_);
						holdStepTimer_ += HOLD_STEP_REPEAT;
					}
				}
			}
			else
			{
				/* 左右入力なし。連打状態を捨てる。*/
				holdStepDir_ = 0;
				holdStepTimer_ = 0.0f;
			}

			/* タブ切替。*/
			if (keyPrevTab || padPrevTab)
			{
				const int now = static_cast<int>(tab_);
				const int count = static_cast<int>(OptionTab::Count);
				ChangeTab(static_cast<OptionTab>((now + count + TAB_STEP_PREV) % count));
				PlaySystemSE(enSoundKind_MoveCursor);
			}
			if (keyNextTab || padNextTab)
			{
				const int now = static_cast<int>(tab_);
				const int count = static_cast<int>(OptionTab::Count);
				ChangeTab(static_cast<OptionTab>((now + count + TAB_STEP_NEXT) % count));
				PlaySystemSE(enSoundKind_MoveCursor);
			}

			/* 初期化（キーボード R / パッド Y）。今の行だけ。*/
			if ((keyReset || padReset) && cursor_ >= CURSOR_MIN_INDEX && cursor_ < rowCount_)
			{
				model_.Reset(*rows_[cursor_]);
				PlaySystemSE(enSoundKind_Reset);
			}

			/* 決定。Command の KeyConfig / PadConfig なら開く。*/
			if (edges.enter && cursor_ >= CURSOR_MIN_INDEX && cursor_ < rowCount_)
			{
				const OptionEntry& entry = *rows_[cursor_];
				if (entry.type != OptionRowType::Command)
					return;

				const OptionCommand command = static_cast<OptionCommand>(entry.item);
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