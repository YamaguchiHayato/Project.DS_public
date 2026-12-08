#include "stdafx.h"
#include "InputMapper.h"
#include "Src/Input/Trigger/DownTrigger.h"
#include "Src/Input/Trigger/PressedTrigger.h"
#include "Src/Input/Trigger/HoldTrigger.h"
#include "Src/Input/Trigger/ToggleTrigger.h"
#include "Src/Input/PadConfigStore.h"
#include "Src/Input/InputGuideText.h"
#include <algorithm>


namespace nsApp
{
	namespace nsInput
	{
		namespace
		{
			constexpr float KEYBOARD_AXIS_POSITIVE = 1.0f;
			constexpr float KEYBOARD_AXIS_NEGATIVE = -1.0f;
			constexpr float KEYBOARD_AXIS_ZERO = 0.0f;
			constexpr float STICK_PREFERRED_LENGTH = 0.01f;
			constexpr float PAD_LOOK_TO_MOUSE_SCALE = 25.0f;
		}

		/*
		 * EnTriggerKind の順と一致させること。
		 * Down, Pressed, Hold, Toggle
		 */
		const InputMapper::TriggerCreator InputMapper::TRIGGER_CREATORS[] =
		{
			&DownTrigger::Create,
			&PressedTrigger::Create,
			&HoldTrigger::Create,
			&ToggleTrigger::Create,
		};

		namespace
		{
			/*
			 * EnPhysicalKind の順:
			 * None, Keyboard, MouseButton, MouseWheelUp, MouseWheelDown, PadButton
			 */
			constexpr int PHYSICAL_KIND_TO_DEVICE[] =
			{
				InputMapper::DEVICE_INDEX_INVALID,
				InputMapper::DEVICE_INDEX_KEYBOARD,
				InputMapper::DEVICE_INDEX_MOUSE,
				InputMapper::DEVICE_INDEX_MOUSE,
				InputMapper::DEVICE_INDEX_MOUSE,
				InputMapper::DEVICE_INDEX_GAMEPAD,
			};

			constexpr bool PHYSICAL_KIND_USES_TABLE_CODE[] =
			{
				false,
				false,
				false,
				true,
				true,
				false,
			};

			constexpr int PHYSICAL_KIND_TO_CODE[] =
			{
				0,
				0,
				0,
				MouseDevice::CODE_WHEEL_UP,
				MouseDevice::CODE_WHEEL_DOWN,
				0,
			};
		}


		InputMapper::InputMapper()
		{
			/* デバイス配列を初期化する。*/
			devices_[DEVICE_INDEX_KEYBOARD] = &keyboard_;
			devices_[DEVICE_INDEX_MOUSE] = &mouse_;
			devices_[DEVICE_INDEX_GAMEPAD] = &gamePad_;

			/* デフォルトの Context を作る。*/
			gameplayContext_ = CreateGameplayContext();
			uiContext_ = CreateUIContext();
			UseGameplayContext();

			/* 保存済みのパッド割当があれば、既定の上に載せる。*/
			PadConfigStore::Load(*this);
		}


		void InputMapper::Update(float deltaTime)
		{
			consumedPadChord_ = {};

			/* 生デバイスを先に更新する。*/
			keyboard_.Update();
			mouse_.Update();
			gamePad_.Update();

			/* 視点用カーソル差分を MouseDevice へ書く。*/
			cursorLocker_.Update(mouse_);
			/* ガイド用の有効デバイスを更新する。*/
			InputGuideText::UpdateActiveDevice();

			/* Pause／Option 中は、今のデバイスに合わせてカーソル表示を付け直す。*/
			if (!cursorLocker_.IsLocked())
			{
				const bool pad = InputGuideText::GetActiveDevice() == EnActiveInputDevice::Gamepad;
				SetCursorVisible(!pad);
			}
			/* アクション成立をクリアしてから評価する。*/
			actionActive_.fill(false);

			/* Context が nullptr なら全アクション不成立。*/
			if (activeContext_ != nullptr)
			{
				/* Context の表から Trigger を評価する。*/
				const std::vector<ActionMapping>& mappings = activeContext_->GetMappings();
				for (const ActionMapping& mapping : mappings)
				{
					/* アクション番号が範囲外なら無視する。*/
					const int actionIndex = static_cast<int>(mapping.action_);
					if (actionIndex < 0 || actionIndex >= ACTION_COUNT)
						continue;

					/* 割り当てのいずれかが押されているか。*/
					const bool isPress = IsMappingPressed(mapping);
					IInputTrigger* trigger = triggers_[actionIndex].get();
					if (trigger == nullptr)
						continue;

					/* Trigger を評価して結果を保持する。*/
					actionActive_[actionIndex] = trigger->Update(isPress, deltaTime);
				}
			}

			/* 移動・視点軸を合成する。*/
			RebuildAxes();
		}


		void InputMapper::ConsumePadChord(EnAction action)
		{
			if (activeContext_ == nullptr || !IsActionActive(action))
				return;

			const ActionMapping* chordAction = activeContext_->Find(action); // 組み合わせ入力を探す対象のマッピング。
			if (chordAction == nullptr)
				return;

			for (const auto& chord : chordAction->bindings_)
			{
				if (chord.kind != EnPhysicalKind::PadChord || !IsPhysicalPress(chord))
					continue;

				/* Trigger には生の押下を渡し終えたので、片方を離しただけでは押下エッジを作らない。 */
				consumedPadChord_ = chord;
				for (const auto& mapping : activeContext_->GetMappings())
				{
					const int index = static_cast<int>(mapping.action_); // マッピングに対応する入力状態配列の添字。
					if (index < 0 || index >= ACTION_COUNT || mapping.action_ == action || !actionActive_[index])
						continue;

					const auto isConsumed = [this](const PhysicalBinding& binding) { return IsConsumedPadButton(binding); }; // 組み合わせに使用中のボタンかを判定する。
					const bool usesChordButton = std::any_of(mapping.bindings_.begin(), mapping.bindings_.end(), isConsumed); // 単体操作が組み合わせと入力を共有しているか。
					if (usesChordButton && !IsMappingPressed(mapping))
						actionActive_[index] = false;
				}
				return;
			}
		}


		void InputMapper::SetContext(const InputMappingContext* context)
		{
			/* Context が nullptr なら全アクション不成立。*/
			if (activeContext_ == context)
				return;

			/* 所有は呼び出し側。nullptr なら全アクション不成立。*/
			activeContext_ = context;
			RebuildTriggers();
		}


		void InputMapper::UseGameplayContext()
		{
			/* ゲームプレイ用 Context を有効にする。*/
			SetContext(&gameplayContext_);
			SetCursorLocked(true);
		}


		void InputMapper::ResetGameplayToDefault()
		{
			/* 既定の Context を作り直す。*/
			gameplayContext_ = CreateGameplayContext();
			uiContext_ = CreateUIContext();

			/* 今プレイ用を見ているなら付け直す。*/
			if (activeContext_ == &gameplayContext_ || activeContext_ == &uiContext_)
				UseGameplayContext();
			else
				RebuildTriggers();
		}


		void InputMapper::UseUIContext()
		{
			/* UI 用 Context を有効にする。*/
			SetContext(&uiContext_);
			SetCursorLocked(false);

			/* パッド操作中の Pause／Option ではカーソルを出さない。*/
			const bool pad = InputGuideText::GetActiveDevice() == EnActiveInputDevice::Gamepad;
			SetCursorVisible(!pad);
		}


		void InputMapper::SetCursorLocked(bool enable)
		{
			/* 視点用カーソルロックの ON/OFF。ゲームプレイ中は true、ポーズ中は false を想定。*/
			cursorLocker_.SetLocked(enable);
		}


		bool InputMapper::IsActionActive(EnAction action) const
		{
			/* アクション番号が範囲外なら false。*/
			const int actionIndex = static_cast<int>(action);

			/* アクション番号が範囲外なら false。*/
			if (actionIndex < 0 || actionIndex >= ACTION_COUNT)
				return false;

			/* Trigger の結果を返す。未登録なら false。*/
			return actionActive_[actionIndex];
		}


		bool InputMapper::IsActionHeld(EnAction action) const
		{
			const ActionMapping* mapping = activeContext_ != nullptr ? activeContext_->Find(action) : nullptr; // 長押し状態を調べる操作のマッピング。
			return mapping != nullptr && IsMappingPressed(*mapping);
		}


		Vector2 InputMapper::GetMoveAxis() const
		{
			/* 左スティック＋キーボードの移動軸。X=左右(右+) Y=前後(前+)。おおむね -1〜1。*/
			return moveAxis_;
		}


		Vector2 InputMapper::GetLookAxis() const
		{
			/* 右スティック＋マウスの視点軸。X=左右(右+) Y=上下(下+)。おおむね -1〜1。*/
			return lookAxis_;
		}


		Vector2 InputMapper::GetCursorSpritePos() const
		{
			/* UI 用のスプライト空間カーソル位置。*/
			return mouse_.GetSpritePos();
		}


		void InputMapper::RebuildTriggers()
		{
			consumedPadChord_ = {};

			/* まず全 Trigger を破棄する。*/
			for (int i = 0; i < ACTION_COUNT; ++i)
			{
				/* Trigger を破棄してアクション成立をクリアする。*/
				triggers_[i].reset();
				actionActive_[i] = false;
			}

			/* Context が nullptr なら全アクション不成立。*/
			if (activeContext_ == nullptr)
				return;

			/* Context の表から Trigger を作り直す。*/
			const std::vector<ActionMapping>& mappings = activeContext_->GetMappings();
			for (const ActionMapping& mapping : mappings)
			{
				/* アクション番号が範囲外なら無視する。*/
				const int actionIndex = static_cast<int>(mapping.action_);
				if (actionIndex < 0 || actionIndex >= ACTION_COUNT)
					continue;

				/* Trigger を作り直す。*/
				triggers_[actionIndex] = CreateTrigger(mapping);
				if (triggers_[actionIndex] != nullptr)
					triggers_[actionIndex]->Reset();
			}
		}


		std::unique_ptr<IInputTrigger> InputMapper::CreateTrigger(const ActionMapping& mapping)
		{
			/* EnTriggerKind の順と一致させること。*/
			const int index = static_cast<int>(mapping.triggerKind_);
			if (index < 0 || index >= TRIGGER_CREATOR_COUNT)
				return PressedTrigger::Create(mapping);

			/* Trigger 生成関数を呼ぶ。*/
			return TRIGGER_CREATORS[index](mapping);
		}


		bool InputMapper::IsPhysicalPress(const PhysicalBinding& binding) const
		{
			if (binding.kind == EnPhysicalKind::PadChord)
				return gamePad_.IsPressed(binding.modifierCode) && gamePad_.IsPressed(binding.code);

			/* EnPhysicalKind の順と一致させること。*/
			const int kindIndex = static_cast<int>(binding.kind);
			const int kindCount = static_cast<int>(sizeof(PHYSICAL_KIND_TO_DEVICE)/ sizeof(PHYSICAL_KIND_TO_DEVICE[0]));

			/* kindIndex が範囲外なら false。*/
			if (kindIndex < 0 || kindIndex >= kindCount)
				return false;

			/* kindIndex からデバイスを特定する。DEVICE_INDEX_INVALID なら false。*/
			const int deviceIndex = PHYSICAL_KIND_TO_DEVICE[kindIndex];
			if (deviceIndex == DEVICE_INDEX_INVALID)
				return false;

			/* デバイスが nullptr なら false。*/
			IInputDevice* device = devices_[deviceIndex];
			if (device == nullptr)
				return false;

			/* kindIndex からコードを特定する。PHYSICAL_KIND_USES_TABLE_CODE が true なら PHYSICAL_KIND_TO_CODE を使う。*/
			const int code = PHYSICAL_KIND_USES_TABLE_CODE[kindIndex] ? PHYSICAL_KIND_TO_CODE[kindIndex] : binding.code;

			/* デバイスに押下を問い合わせる。*/
			return device->IsPressed(code);
		}


		bool InputMapper::IsConsumedPadButton(const PhysicalBinding& binding) const
		{
			const bool bHasChord = consumedPadChord_.kind == EnPhysicalKind::PadChord; // 組み合わせ入力を消費中か。
			const bool bMatches = binding.code == consumedPadChord_.code || binding.code == consumedPadChord_.modifierCode; // 構成ボタンのどちらかに一致するか。
			return bHasChord && binding.kind == EnPhysicalKind::PadButton && bMatches;
		}


		bool InputMapper::IsMappingPressed(const ActionMapping& mapping) const
		{
			/* 割り当てに書かれた bindings のいずれかが押されているか。*/
			for (const PhysicalBinding& binding : mapping.bindings_)
			{
				/* 1つでも押されていれば true を返す。*/
				if (!IsConsumedPadButton(binding) && IsPhysicalPress(binding))
					return true;
			}

			/* いずれも押されていなければ false。*/
			return false;
		}


		void InputMapper::RebuildAxes()
		{
			/* キーボード／割り当て由来のデジタル移動。*/
			float digitalX = KEYBOARD_AXIS_ZERO;
			float digitalY = KEYBOARD_AXIS_ZERO;

			/* WASD などのキーボード移動を合算する。*/
			if (IsActionActive(EnAction::MoveRight))
				digitalX += KEYBOARD_AXIS_POSITIVE;
			if (IsActionActive(EnAction::MoveLeft))
				digitalX += KEYBOARD_AXIS_NEGATIVE;
			if (IsActionActive(EnAction::MoveForward))
				digitalY += KEYBOARD_AXIS_POSITIVE;
			if (IsActionActive(EnAction::MoveBack))
				digitalY += KEYBOARD_AXIS_NEGATIVE;
			
			/* デジタル移動を Vector2 にする。*/
			Vector2 digitalMove(digitalX, digitalY);

			/* 左スティック → デッドゾーン → 感度。*/
			Vector2 stickMove(gamePad_.GetLeftStickX(), gamePad_.GetLeftStickY());
			stickMove = moveDeadZone_.Apply(stickMove);
			stickMove = moveSensitivity_.Apply(stickMove);

			/* スティックが動いていれば優先、否则デジタル。*/
			moveAxis_ = (stickMove.GetLength() > STICK_PREFERRED_LENGTH) ? stickMove : digitalMove;

			/* マウス視点Δ → 感度。*/
			Vector2 mouseLook(mouse_.GetLookDeltaX(), mouse_.GetLookDeltaY());
			mouseLook = mouseLookSensitivity_.Apply(mouseLook);

			/* 右スティック → デッドゾーン → 感度。*/
			/* スティックは -1〜1、マウスは px。同じ後段係数に乗せるため底上げする。*/
			Vector2 padLook(gamePad_.GetRightStickX(), gamePad_.GetRightStickY());
			/* マウスは画面座標(上が負)、スティックは XInput(上が正)。合わせる。*/
			padLook.y = -padLook.y;
			padLook = lookDeadZone_.Apply(padLook);
			padLook = padLookSensitivity_.Apply(padLook);
			padLook.x *= PAD_LOOK_TO_MOUSE_SCALE;
			padLook.y *= PAD_LOOK_TO_MOUSE_SCALE;

			/* 合算してから軸反転。*/
			lookAxis_ = lookInvert_.Apply(Vector2(mouseLook.x + padLook.x, mouseLook.y + padLook.y));
		}


		bool InputMapper::TryGetPadButton(EnAction action, nsK2EngineLow::EnButton& outButton) const
		{
			/* アクション番号が範囲外なら false。*/
			const ActionMapping* found = gameplayContext_.Find(action);
			if (found == nullptr)
				return false;

			/* 割り当てのいずれかが PadButton か。*/
			for (const PhysicalBinding& binding : found->bindings_)
			{
				/* PadButton なら outButton に書き込んで true を返す。*/
				if (binding.kind != EnPhysicalKind::PadButton)
					continue;

				/* PadButton なら outButton に書き込んで true を返す。*/
				outButton = static_cast<nsK2EngineLow::EnButton>(binding.code);
				return true;
			}

			/* PadButton が無ければ false。*/
			return false;
		}


		bool InputMapper::TryFindActionByPadButton(nsK2EngineLow::EnButton button, EnAction& outAction) const
		{
			/* Gameplay の全割り当てを見て、同じパッドボタンを探す。*/
			const std::vector<ActionMapping>& mappings = gameplayContext_.GetMappings();
			for (const ActionMapping& mapping : mappings)
			{
				for (const PhysicalBinding& binding : mapping.bindings_)
				{
					if (binding.kind != EnPhysicalKind::PadButton)
						continue;
					if (binding.code != static_cast<int>(button))
						continue;

					outAction = mapping.action_;
					return true;
				}
			}
			return false;
		}


		void InputMapper::SetPadButtonOnly(EnAction action, nsK2EngineLow::EnButton button)
		{
			const ActionMapping* found = gameplayContext_.Find(action);
			if (found == nullptr)
				return;

			/* 既存をコピーし、パッド以外を残す。*/
			ActionMapping mapping = *found;
			std::vector<PhysicalBinding> kept;
			kept.reserve(mapping.bindings_.size());

			/* PadButton 以外を残す。*/
			for (const PhysicalBinding& binding : mapping.bindings_)
			{
				if (binding.kind != EnPhysicalKind::PadButton)
					kept.push_back(binding);
			}

			/* 新しい PadButton を足す。*/
			kept.push_back(PhysicalBinding::PadButton(button));
			mapping.bindings_ = std::move(kept);
			gameplayContext_.AddOrReplace(mapping);
		}


		void InputMapper::ClearPadButtonOnly(EnAction action)
		{
			const ActionMapping* found = gameplayContext_.Find(action);
			if (found == nullptr)
				return;

			/* 既存をコピーし、パッド以外だけ残す。*/
			ActionMapping mapping = *found;
			std::vector<PhysicalBinding> kept;
			kept.reserve(mapping.bindings_.size());

			for (const PhysicalBinding& binding : mapping.bindings_)
			{
				if (binding.kind != EnPhysicalKind::PadButton)
					kept.push_back(binding);
			}

			mapping.bindings_ = std::move(kept);
			gameplayContext_.AddOrReplace(mapping);
		}


		void InputMapper::ClearPadButtonFromOthers(nsK2EngineLow::EnButton button, EnAction keepAction)
		{
			/* keepAction 以外で同じボタンを持っている操作を未割当にする。*/
			const std::vector<ActionMapping>& mappings = gameplayContext_.GetMappings();
			std::vector<EnAction> toClear;
			toClear.reserve(mappings.size());

			for (const ActionMapping& mapping : mappings)
			{
				if (mapping.action_ == keepAction)
					continue;

				for (const PhysicalBinding& binding : mapping.bindings_)
				{
					if (binding.kind != EnPhysicalKind::PadButton)
						continue;
					if (binding.code != static_cast<int>(button))
						continue;

					toClear.push_back(mapping.action_);
					break;
				}
			}

			for (EnAction action : toClear)
				ClearPadButtonOnly(action);
		}


		bool InputMapper::RemapPadButton(EnAction action, nsK2EngineLow::EnButton button)
		{
			/* 対象アクションが無ければ失敗。*/
			const ActionMapping* found = gameplayContext_.Find(action);
			if (found == nullptr)
				return false;

			/* いまのパッド割当。*/
			nsK2EngineLow::EnButton oldButton = nsK2EngineLow::enButtonA;
			const bool hasOld = TryGetPadButton(action, oldButton);

			/* 同じボタンなら何もしない。*/
			if (hasOld && oldButton == button)
				return true;

			/* 新しいボタンを使っている他の操作。*/
			EnAction otherAction = EnAction::Count;
			const bool hasOther = TryFindActionByPadButton(button, otherAction);
			if (hasOther && otherAction == action)
				return true;

			if (hasOther && hasOld)
			{
				/* 両方とも割当あり → 入れ替え。*/
				SetPadButtonOnly(action, button);
				SetPadButtonOnly(otherAction, oldButton);

				/* 二重割当が残っていたら掃除。*/
				ClearPadButtonFromOthers(button, action);
				ClearPadButtonFromOthers(oldButton, otherAction);
			}
			else if (hasOther)
			{
				/* 自分は未割当、相手あり → 相手を未割当にして奪う。*/
				ClearPadButtonOnly(otherAction);
				SetPadButtonOnly(action, button);
				ClearPadButtonFromOthers(button, action);
			}
			else
			{
				/* 空きボタン → そのまま付ける。*/
				SetPadButtonOnly(action, button);
				ClearPadButtonFromOthers(button, action);
			}

			/* 今プレイ用を見ているなら Trigger を更新。*/
			if (activeContext_ == &gameplayContext_)
				RebuildTriggers();

			return true;
		}
	}
}