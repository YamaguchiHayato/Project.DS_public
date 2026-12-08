#include "stdafx.h"
#include "PadConfigUI.h"
#include "PadConfigSlot.h"
#include "Src/UI/Option/OptionStyle.h"
#include "Src/Input/CursorLocker/InputMapper.h"
#include "PadButtonDisplay.h"
#include "Src/Input/PadConfigStore.h"

namespace
{
	const char* DIM_SPRITE_PATH = "Assets/sprite/white.dds"; //! 暗幕・線用の白テクスチャ。
	const char* SPRITE_FX = "Assets/shader/sprite.fx";
	using namespace nsApp::nsUI::nsMenuRawInput;

	constexpr float TITLE_Y = 320.0f;
	constexpr float GUIDE_Y = -340.0f;
	constexpr float TITLE_SCALE = 0.7f;
	constexpr float GUIDE_SCALE = 0.4f;
	constexpr float LABEL_SCALE = 0.42f;

	/* 仕様: 本体中心 Y=-20、半透明。*/
	constexpr float CONTROLLER_CENTER_Y = -20.0f;
	const Vector4 CONTROLLER_COLOR = { 1.0f, 1.0f, 1.0f, 0.35f };

	/* アイコンは本体側、文字はアイコンの外側。*/
	constexpr float ICON_INSET_X = 100.0f;
	constexpr float LABEL_GAP_X = 36.0f;

	/* 暗幕の色。*/
	const Vector4 PAD_DIM_COLOR = { 0.0f, 0.0f, 0.0f, 0.96f };

	/* 線: 非選択 1.5/0.65、選択 2.5/1.0。先端ドット 5x5。*/
	constexpr float LINE_BASE = 4.0f;			//! lineSprite_ の Init 幅高さ。
	constexpr float LINE_THICK_IDLE = 1.5f;
	constexpr float LINE_THICK_SELECT = 2.5f;
	constexpr float DOT_SIZE = 5.0f;
	const Vector4 LINE_COLOR_IDLE = { 1.0f, 1.0f, 1.0f, 0.65f };
	const Vector4 LINE_COLOR_SELECT = { 1.0f, 1.0f, 1.0f, 1.0f };

	/* 選択プレート下端のシアン線。*/
	const Vector4 SELECT_UNDERLINE = { 0.3f, 0.9f, 1.0f, 1.0f };


}


namespace nsApp
{
	namespace nsUI
	{
		bool PadConfigUI::Start()
		{
			canvas_.Start();

			/* 白テクスチャを先に読む（暗幕・線で共用）。これが無いと Draw で落ちる。*/
			{
				wchar_t path[260] = {};
				size_t converted = 0;
				mbstowcs_s(&converted, path, DIM_SPRITE_PATH, 259);
				dimTexture_.InitFromDDSFile(path);
			}

			/* 全画面の暗い幕。*/
			{
				SpriteInitData data;
				data.m_textures[0] = &dimTexture_;
				data.m_fxFilePath = SPRITE_FX;
				data.m_width = FRAME_BUFFER_W;
				data.m_height = FRAME_BUFFER_H;
				data.m_alphaBlendMode = AlphaBlendMode_None;
				data.m_colorBufferFormat[0] = g_renderingEngine->GetMainRenderTarget().GetColorBufferFormat();
				dimSprite_.Init(data);
			}

			/* 引き出し線・ドット用。*/
			{
				SpriteInitData data;
				data.m_textures[0] = &dimTexture_;
				data.m_fxFilePath = SPRITE_FX;
				data.m_width = 4;
				data.m_height = 4;
				data.m_alphaBlendMode = AlphaBlendMode_Trans;
				data.m_colorBufferFormat[0] = g_renderingEngine->GetMainRenderTarget().GetColorBufferFormat();
				lineSprite_.Init(data);
			}

			/* アイコンを読む。DDS は GamepadIconPaths が寿命を持つ。*/
			icons_.Start();
			/* キー用／パッド用の案内。表示は GetText だけ使う。*/
			normalGuide_.SetTexts(L"Esc 戻る   上下左右 選択   Enter 変更   R 初期化",L"B 戻る   十字 選択   A 変更   Y 初期化");
			waitingGuide_.SetTexts(L"パッドのボタンを押す   Esc キャンセル",L"パッドのボタンを押す");
			SeedEdges();

			return true;
		}


		void PadConfigUI::SeedEdges()
		{
			/* 開いた瞬間の押しっぱなしを新規入力にしない。*/
			wasW_ = nsMenuRawInput::IsKeyOrDown('W', VK_UP);
			wasS_ = nsMenuRawInput::IsKeyOrDown('S', VK_DOWN);
			wasEnter_ = nsMenuRawInput::IsKeyDown(VK_RETURN);
			wasEscape_ = nsMenuRawInput::IsKeyDown(VK_ESCAPE);

			/* パッドの上下とスティックの上下左右をまとめて読む。*/
			bool stickUp = false;
			bool stickDown = false;
			bool stickLeft = false;
			bool stickRight = false;
			nsMenuRawInput::ReadPadStickMenu(stickUp, stickDown, stickLeft, stickRight);

			/* パッドの上下とスティックの上下をまとめて読む。*/
			wasPadUp_ = nsMenuRawInput::IsPadOrStickDown(nsK2EngineLow::enButtonUp, stickUp);
			wasPadDown_ = nsMenuRawInput::IsPadOrStickDown(nsK2EngineLow::enButtonDown, stickDown);
			wasPadA_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonA);
			wasPadB_ = nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonB);

			/* 左右（キーボード A/D・矢印、パッド十字＋スティック）。*/
			wasKeyLeft_ = nsMenuRawInput::IsKeyOrDown('A', VK_LEFT);
			wasKeyRight_ = nsMenuRawInput::IsKeyOrDown('D', VK_RIGHT);
			wasPadLeft_ = nsMenuRawInput::IsPadOrStickDown(nsK2EngineLow::enButtonLeft, stickLeft);
			wasPadRight_ = nsMenuRawInput::IsPadOrStickDown(nsK2EngineLow::enButtonRight, stickRight);
		}


		void PadConfigUI::Update()
		{
			/* 上下・決定・戻るの入力をまとめて処理する。*/
			UpdateMenuInput();
		}


		void PadConfigUI::UpdateMenuInput()
		{
			/* --- キーボード／パッドの生入力をまとめて、上／下／決定／戻るのエッジを検出する。--- */
			nsMenuRawInput::PollSimpleMenuEdges(wasW_, wasS_, wasEnter_, wasEscape_,wasPadUp_, wasPadDown_, wasPadA_, wasPadB_,edges_);

			/* 左右は別ポーリング。*/
			bool stickUp = false;
			bool stickDown = false;
			bool stickLeft = false;
			bool stickRight = false;
			nsMenuRawInput::ReadPadStickMenu(stickUp, stickDown, stickLeft, stickRight);

			/* 左右のエッジを検出する。*/
			const bool keyLeft = nsMenuRawInput::PollKeyOrEdge('A', VK_LEFT, wasKeyLeft_);
			const bool keyRight = nsMenuRawInput::PollKeyOrEdge('D', VK_RIGHT, wasKeyRight_);
			const bool padLeft = nsMenuRawInput::PollPadOrStickEdge(nsK2EngineLow::enButtonLeft, stickLeft, wasPadLeft_);
			const bool padRight = nsMenuRawInput::PollPadOrStickEdge(nsK2EngineLow::enButtonRight, stickRight, wasPadRight_);

			/* 左右と R は PollSimpleMenuEdges 外なので、ここで案内デバイスを更新する。*/
			const bool resetKey = nsMenuRawInput::PollKeyEdge('R', wasResetKey_);
			const bool moveLeft = keyLeft || padLeft;
			const bool moveRight = keyRight || padRight;
			constexpr int COLUMN_COUNT = 8;

			/* キャンセル処理。待ち中なら待ち解除、通常なら画面を閉じる。*/
			if (HandleCancel())
				return;

			/* ----- 割り当て待ち ----- */
			if (waiting_)
			{
				/* 決定を押しっぱなしにしているあいだは、キャプチャを開始しない。*/
				const bool confirmHeld = nsMenuRawInput::IsKeyDown(VK_RETURN) || nsMenuRawInput::IsPadButtonDown(nsK2EngineLow::enButtonA);

				/* 決定を離してからキャプチャ開始するためのゲート。*/
				if (!confirmHeld)
					wasConfirmHeld_ = false;

				/* 決定を離してからキャプチャ開始する。*/
				if (!wasConfirmHeld_)
				{
					/* キャプチャ対象のパッドボタンを探す。*/
					nsK2EngineLow::EnButton captured = nsK2EngineLow::enButtonA;
					if (TryCapturePadButton(captured))
					{
						/* スロットの物理ボタンと押したボタンを入れ替える。*/
						if (ApplySlotSwap(PAD_CONFIG_SLOTS[cursor_].button, captured))
							waiting_ = false;
					}
				}
				return;
			}

			/* R でパッド割当を既定に戻す。*/
			if (resetKey)
			{
				nsInput::PadConfigStore::Reset(nsInput::InputMapper::GetInputManager());
				return;
			}

			/* 決定 → 待ちへ（割り当てなし行はスキップ）。*/
			if (edges_.enter)
			{
				/* 決定 → 待ちへ（なしスロットも含む）。*/
				if (edges_.enter)
				{
					waiting_ = true;
					wasConfirmHeld_ = true;
					wasWaitingEsc_ = nsMenuRawInput::IsKeyDown(VK_ESCAPE);
					return;
				}
			}

			/* 左右で列移動。*/
			if (moveRight && cursor_ < COLUMN_COUNT)
				cursor_ += COLUMN_COUNT;
			if (moveLeft && cursor_ >= COLUMN_COUNT)
				cursor_ -= COLUMN_COUNT;

			/* 上下は同じ列の中だけ。*/
			if (cursor_ < COLUMN_COUNT)
			{
				/* 上下で行移動。*/
				if (edges_.up && cursor_ > 0)
					cursor_--;
				if (edges_.down && cursor_ < COLUMN_COUNT - 1)
					cursor_++;
			}
			else
			{
				/* 上下で行移動。*/
				if (edges_.up && cursor_ > COLUMN_COUNT)
					cursor_--;
				if (edges_.down && cursor_ < PAD_CONFIG_SLOT_COUNT - 1)
					cursor_++;
			}
		}


		void PadConfigUI::PlaceController()
		{
			/* コントローラ本体の位置と乗算色を更新する。*/
			Sprite* sprite = icons_.GetSprite(GamepadIconPaths::EnIcon::Controller);
			if (sprite == nullptr)
				return;

			/* 半透明にして、上に乗る白線が見えるようにする。*/
			sprite->SetMulColor(CONTROLLER_COLOR);
			sprite->Update({ 0.0f, CONTROLLER_CENTER_Y, 0.0f },Quaternion::Identity,{ 1.0f, 1.0f, 1.0f },{ 0.5f, 0.5f });
		}


		void PadConfigUI::PlaceIcon(GamepadIconPaths::EnIcon icon, const Vector2& center, bool selected)
		{
			/* アイコンの位置と乗算色を更新する。*/
			Sprite* sprite = icons_.GetSprite(icon);
			if (sprite == nullptr)
				return;

			/* 選択中は明るく、非選択は落とす（Option の帯の明暗に近い役割）。*/
			const Vector4 color = selected ? Vector4{ 1.0f, 1.0f, 1.0f, 1.0f } : Vector4{ 0.55f, 0.55f, 0.55f, 0.9f };

			/* 枠の中心に置く。UV は中央を基準にする。*/
			sprite->SetMulColor(color);
			sprite->Update({ center.x, center.y, 0.0f },Quaternion::Identity,{ 1.0f, 1.0f, 1.0f },{ 0.5f, 0.5f });
		}


		void PadConfigUI::DrawSlots(RenderContext& /*rc*/)
		{
			/* アイコン位置だけ更新。枠・線・文字は OnRender2D で描く。*/
			for (int index = 0; index < PAD_CONFIG_SLOT_COUNT; index++)
			{
				/* スロット情報を取得。*/
				const PadConfigSlot& slot = PAD_CONFIG_SLOTS[index];
				const bool selected = (index == cursor_);
				const bool isLeft = slot.boxCenter.x < 0.0f;

				/* 左列は右寄り（本体側）、右列は左寄り（本体側）。*/
				const float iconX = isLeft ? slot.boxCenter.x + ICON_INSET_X : slot.boxCenter.x - ICON_INSET_X;

				/* アイコンの位置と色を更新する。*/
				PlaceIcon(slot.icon, { iconX, slot.boxCenter.y }, selected);
			}
		}


		void PadConfigUI::Render(RenderContext& rc)
		{
			PlaceController();
			DrawSlots(rc);

			/* 先に自分を登録（暗幕・本体・線・枠・アイコン）。*/
			g_renderingEngine->AddRenderObject(this);

			/* 文字は後から登録 → 暗幕の上に乗る。*/
			canvas_.BeginQueue();
			canvas_.DrawString(rc, L"コントローラー設定",{ 0.0f, TITLE_Y }, TITLE_SCALE,nsOptionStyle::TEXT_LIGHT, TextAlign::Center);

			/* スロットのラベルを描く。*/
			for (int index = 0; index < PAD_CONFIG_SLOT_COUNT; index++)
			{
				/* スロット情報を取得。*/
				const PadConfigSlot& slot = PAD_CONFIG_SLOTS[index];
				const bool selected = (index == cursor_);
				const bool isLeft = slot.boxCenter.x < 0.0f;

				/* 左列は右寄り（本体側）、右列は左寄り（本体側）。*/
				const float iconX = isLeft ? slot.boxCenter.x + ICON_INSET_X : slot.boxCenter.x - ICON_INSET_X;
				const float labelX = isLeft ? iconX - LABEL_GAP_X : iconX + LABEL_GAP_X;
				const TextAlign align = isLeft ? TextAlign::Right : TextAlign::Left;
				const Vector4 textColor = selected ? nsOptionStyle::TEXT_DARK : nsOptionStyle::TEXT_LIGHT;

				/* この物理ボタンに付いている操作名を出す。*/
				nsInput::EnAction bound = nsInput::EnAction::Count;
				nsInput::InputMapper::GetInputManager().TryFindActionByPadButton(slot.button, bound);
				const wchar_t* label = PadButtonDisplay::ToActionLabel(bound);
				canvas_.DrawString(rc, label, { labelX, slot.boxCenter.y }, LABEL_SCALE, textColor, align);
			}

			canvas_.DrawString(rc, L"解放  LT + RB", { 0.0f, GUIDE_Y + 37.0f }, GUIDE_SCALE, nsOptionStyle::TEXT_LIGHT, TextAlign::Center);

			/* 下のガイド文字列を描く。*/
			const wchar_t* guide = waiting_ ? waitingGuide_.GetText() : normalGuide_.GetText();
			canvas_.DrawString(rc, guide, { 0.0f, GUIDE_Y }, GUIDE_SCALE, nsOptionStyle::TEXT_LIGHT, TextAlign::Center);
		}


		void PadConfigUI::QueueAxisLine(RenderContext& /*rc*/, const Vector2& from, const Vector2& to, const Vector4& color, float thickness)
		{
			const float dx = to.x - from.x;
			const float dy = to.y - from.y;
			const float ax = fabsf(dx);
			const float ay = fabsf(dy);
			if (ax < 0.5f && ay < 0.5f)
				return;

			const Vector2 center = { (from.x + to.x) * 0.5f, (from.y + to.y) * 0.5f };
			if (ax >= ay)
				canvas_.DrawBox(center, { ax, thickness }, color);
			else
				canvas_.DrawBox(center, { thickness, ay }, color);
		}


		void PadConfigUI::QueueLeaderLines(RenderContext& rc, const PadConfigSlot& slot, bool selected)
		{
			/* アイコンの中心からアンカーまで、2本の線を描く。*/
			const bool isLeft = slot.boxCenter.x < 0.0f;
			const float iconX = isLeft ? slot.boxCenter.x + ICON_INSET_X : slot.boxCenter.x - ICON_INSET_X;

			/* アイコンの半分の幅を足す／引く。*/
			constexpr float ICON_HALF = 24.0f;
			const float slotEdgeX = isLeft ? iconX + ICON_HALF : iconX - ICON_HALF;

			/* 2本の線の端点を計算する。*/
			const Vector2 slotEdge = { slotEdgeX, slot.boxCenter.y };
			const Vector2 bend = { slot.anchorPos.x, slot.boxCenter.y };
			const Vector2 tip = slot.anchorPos;
			const Vector4 color = selected ? LINE_COLOR_SELECT : LINE_COLOR_IDLE;
			const float thickness = selected ? LINE_THICK_SELECT : LINE_THICK_IDLE;

			QueueAxisLine(rc, slotEdge, bend, color, thickness);
			if (fabsf(bend.y - tip.y) >= 1.0f)
				QueueAxisLine(rc, bend, tip, color, thickness);

			/* 先端のドット。*/
			canvas_.DrawBox(tip, { DOT_SIZE, DOT_SIZE }, color);
		}


		void PadConfigUI::OnRender2D(RenderContext& rc)
		{
			canvas_.BeginQueue();

			/* 1) 暗幕（white.dds を黒で塗りつぶし）。*/
			dimSprite_.SetMulColor(PAD_DIM_COLOR);
			dimSprite_.Update(Vector3::Zero, Quaternion::Identity, Vector3::One, { 0.5f, 0.5f });
			dimSprite_.Draw(rc);

			/* 1) 暗幕（選択帯と同じ canvas 経路）。*/
			canvas_.DrawBox({ 0.0f, 0.0f },{ static_cast<float>(FRAME_BUFFER_W), static_cast<float>(FRAME_BUFFER_H) },PAD_DIM_COLOR);
			canvas_.FlushBoxes(rc);

			/* 2) コントローラ。*/
			Sprite* controller = icons_.GetSprite(GamepadIconPaths::EnIcon::Controller);
			if (controller != nullptr)
				controller->Draw(rc);

			/* 3) ガイド線をキュー → まとめて描く。*/
			for (int index = 0; index < PAD_CONFIG_SLOT_COUNT; index++)
				QueueLeaderLines(rc, PAD_CONFIG_SLOTS[index], index == cursor_);
			canvas_.FlushBoxes(rc);

			/* 4) 選択帯。*/
			{
				const PadConfigSlot& slot = PAD_CONFIG_SLOTS[cursor_];
				canvas_.DrawBox(slot.boxCenter, slot.boxSize, nsOptionStyle::SELECT_COLOR);
				const float underY = slot.boxCenter.y - slot.boxSize.y * 0.5f + 1.5f;
				canvas_.DrawBox({ slot.boxCenter.x, underY }, { slot.boxSize.x, 3.0f }, SELECT_UNDERLINE);
			}
			canvas_.FlushBoxes(rc);

			/* 5) アイコン。*/
			for (int index = 0; index < PAD_CONFIG_SLOT_COUNT; index++)
			{
				Sprite* sprite = icons_.GetSprite(PAD_CONFIG_SLOTS[index].icon);
				if (sprite != nullptr)
					sprite->Draw(rc);
			}
		}


		bool PadConfigUI::TryCapturePadButton(nsK2EngineLow::EnButton& outButton) const
		{
			/* エンジンの仮想ボタンを順に見る（enButtonNum 未満）。*/
			static const nsK2EngineLow::EnButton kCandidates[] =
			{
				nsK2EngineLow::enButtonA,
				nsK2EngineLow::enButtonB,
				nsK2EngineLow::enButtonX,
				nsK2EngineLow::enButtonY,
				nsK2EngineLow::enButtonLB1,
				nsK2EngineLow::enButtonRB1,
				nsK2EngineLow::enButtonLB2,
				nsK2EngineLow::enButtonRB2,
				nsK2EngineLow::enButtonLB3,
				nsK2EngineLow::enButtonRB3,
				nsK2EngineLow::enButtonUp,
				nsK2EngineLow::enButtonDown,
				nsK2EngineLow::enButtonLeft,
				nsK2EngineLow::enButtonRight,
				nsK2EngineLow::enButtonSelect,
				nsK2EngineLow::enButtonStart,
			};

			/* 押されているボタンがあれば outButton に入れて true を返す。*/
			for (nsK2EngineLow::EnButton button : kCandidates)
			{
				/* 押されているボタンがあれば outButton に入れて true を返す。*/
				if (nsMenuRawInput::IsPadButtonDown(button))
				{
					outButton = button;
					return true;
				}
			}
			return false;
		}


		bool PadConfigUI::ApplySlotSwap(nsK2EngineLow::EnButton slotButton, nsK2EngineLow::EnButton pressedButton)
		{
			/* 同じボタンなら何もしない。*/
			if (slotButton == pressedButton)
				return true;

			nsInput::InputMapper& mapper = nsInput::InputMapper::GetInputManager();

			nsInput::EnAction actionOnSlot = nsInput::EnAction::Count;
			nsInput::EnAction actionOnPressed = nsInput::EnAction::Count;
			const bool hasSlot = mapper.TryFindActionByPadButton(slotButton, actionOnSlot);
			const bool hasPressed = mapper.TryFindActionByPadButton(pressedButton, actionOnPressed);

			/* どちらも未割当なら何もしない。*/
			if (!hasSlot && !hasPressed)
				return true;

			if (hasSlot && hasPressed)
			{
				/* 両方あり → Remap の入れ替え（slot 側操作を pressed ボタンへ）。*/
				if (!mapper.RemapPadButton(actionOnSlot, pressedButton))
					return false;
			}
			else if (hasPressed)
			{
				/* スロットがなし → 押した側の操作をスロットへ移す。*/
				if (!mapper.RemapPadButton(actionOnPressed, slotButton))
					return false;
			}
			else
			{
				/* スロットにあり・押した側がなし → スロットの操作を移す。*/
				if (!mapper.RemapPadButton(actionOnSlot, pressedButton))
					return false;
			}

			nsInput::PadConfigStore::Save();
			return true;
		}


		bool PadConfigUI::HandleCancel()
		{
			/* 待ち中は Esc だけ。B は割り当て対象に残す。*/
			if (waiting_)
			{
				if (nsMenuRawInput::PollKeyEdge(VK_ESCAPE, wasWaitingEsc_))
				{
					waiting_ = false;
					return true;
				}
				return false;
			}

			/* 通常時は Esc/B で閉じる。*/
			if (!edges_.cancel)
				return false;
			close_ = true;
			return true;
		}
	}
}