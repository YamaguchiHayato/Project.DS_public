#include "stdafx.h"
#include "InputMappingContext.h"
#include "Src/Input/Trigger/HoldTrigger.h"
#include <Windows.h>

namespace nsApp
{
	namespace nsInput
	{
		namespace
		{
			/**
			 * @brief Pressed 用の割り当てを1件作る。
			 * @param action 論理操作。
			 * @return 中身が空の ActionMapping(あとで AddBinding する)。
			 */
			ActionMapping MakePressed(EnAction action)
			{
				ActionMapping mapping;
				mapping.action_ = action;
				mapping.triggerKind_ = EnTriggerKind::Pressed;
				mapping.holdSeconds_ = 0.0f;
				return mapping;
			}

			/**
			 * @brief Down 用の割り当てを1件作る。
			 */
			ActionMapping MakeDown(EnAction action)
			{
				ActionMapping mapping;
				mapping.action_ = action;
				mapping.triggerKind_ = EnTriggerKind::Down;
				mapping.holdSeconds_ = 0.0f;
				return mapping;
			}

			/**
			 * @brief Hold 用の割り当てを1件作る。
			 */
			ActionMapping MakeHold(EnAction action, float holdSeconds)
			{
				ActionMapping mapping;
				mapping.action_ = action;
				mapping.triggerKind_ = EnTriggerKind::Hold;
				mapping.holdSeconds_ = holdSeconds;
				return mapping;
			}
		}


		void InputMappingContext::AddOrReplace(const ActionMapping& mapping)
		{
			/* 同じアクションが既にあれば上書きする。*/
			for (ActionMapping& existing : mappings_)
			{
				/* 既に同じアクションがあれば上書きする。*/
				if (existing.action_ == mapping.action_)
				{
					existing = mapping;
					return;
				}
			}

			/* 無ければ末尾に足す。*/
			mappings_.push_back(mapping);
		}


		const ActionMapping* InputMappingContext::Find(EnAction action) const
		{
			/* 同じアクションが既にあれば上書きする。*/
			for (const ActionMapping& mapping : mappings_)
			{
				/* 既に同じアクションがあれば上書きする。*/
				if (mapping.action_ == action)
					return &mapping;
			}

			/* 無ければ nullptr を返す。*/
			return nullptr;
		}


		InputMappingContext CreateGameplayContext()
		{
			/* --- Gameplay 用の割り当てを作る。--- */
			InputMappingContext context;

			/* --- 移動(デジタル)。スティック合成は Mapper 側。--- */
			{
				ActionMapping mapping = MakeDown(EnAction::MoveForward);
				mapping.AddBinding(PhysicalBinding::Keyboard('W'));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakeDown(EnAction::MoveBack);
				mapping.AddBinding(PhysicalBinding::Keyboard('S'));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakeDown(EnAction::MoveLeft);
				mapping.AddBinding(PhysicalBinding::Keyboard('A'));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakeDown(EnAction::MoveRight);
				mapping.AddBinding(PhysicalBinding::Keyboard('D'));
				context.AddOrReplace(mapping);
			}

			/* --- 射撃 / ADS --- */
			{
				ActionMapping mapping = MakeDown(EnAction::Fire);
				mapping.AddBinding(PhysicalBinding::MouseButton(nsK2EngineLow::enMouseButtonLeft));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonRB2));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakeDown(EnAction::Ads);
				mapping.AddBinding(PhysicalBinding::MouseButton(nsK2EngineLow::enMouseButtonRight));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonLB2));
				context.AddOrReplace(mapping);
			}

			/* --- 武器切替(あなたの EnAction 名に合わせる) --- */
			{
				ActionMapping mapping = MakePressed(EnAction::NextWeapon);
				mapping.AddBinding(PhysicalBinding::WheelUp());
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonRight));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::CurrentWeapon);
				mapping.AddBinding(PhysicalBinding::WheelDown());
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonLeft));
				context.AddOrReplace(mapping);
			}

			/* --- その他ゲームプレイ(Pressed) --- */
			{
				ActionMapping mapping = MakePressed(EnAction::Reload);
				mapping.AddBinding(PhysicalBinding::Keyboard('R'));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonX));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::Interact);
				mapping.AddBinding(PhysicalBinding::Keyboard('E'));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonA));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::Light);
				mapping.AddBinding(PhysicalBinding::Keyboard('F'));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonSelect));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::Pause);
				mapping.AddBinding(PhysicalBinding::Keyboard(VK_ESCAPE));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonStart));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::Throw);
				mapping.AddBinding(PhysicalBinding::Keyboard('G'));
				mapping.AddBinding(PhysicalBinding::Keyboard('3'));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonY));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::QuickItem);
				mapping.AddBinding(PhysicalBinding::Keyboard('5'));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonUp));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::Shove);
				mapping.AddBinding(PhysicalBinding::Keyboard('V'));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonRB1));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::Slide);
				mapping.AddBinding(PhysicalBinding::Keyboard(VK_SPACE));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonLB1));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::JustDodge);
				mapping.AddBinding(PhysicalBinding::Keyboard('Q'));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonRB3));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::Awakening);
				mapping.AddBinding(PhysicalBinding::Keyboard('X'));
				mapping.AddBinding(PhysicalBinding::PadChord(nsK2EngineLow::enButtonLB2, nsK2EngineLow::enButtonRB1));
				context.AddOrReplace(mapping);
			}
#ifndef ENABLE_DEBUG_COMMANDS
			/* Releaseの動作確認でも、デバッガーから起動したときはF2で支給できる。 */
			if (::IsDebuggerPresent())
#endif
			{
				ActionMapping mapping = MakePressed(EnAction::DebugGiveValpurgis);
				mapping.AddBinding(PhysicalBinding::Keyboard(VK_F2));
				context.AddOrReplace(mapping);
			}
#ifdef ENABLE_DEBUG_COMMANDS
			for (const auto& [action, key] : {
				std::pair{ EnAction::DebugReloadValpurgis, VK_F3 },
				std::pair{ EnAction::DebugToggleMiasma, VK_F4 } })
			{
				ActionMapping mapping = MakePressed(action);
				mapping.AddBinding(PhysicalBinding::Keyboard(key));
				context.AddOrReplace(mapping);
			}
#endif
			{
				ActionMapping mapping = MakePressed(EnAction::MainWeapon);
				mapping.AddBinding(PhysicalBinding::Keyboard('1'));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::SubWeapon);
				mapping.AddBinding(PhysicalBinding::Keyboard('2'));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::ViewMode);
				mapping.AddBinding(PhysicalBinding::Keyboard('T'));
				context.AddOrReplace(mapping);
			}

			/* --- ダッシュ / しゃがみは Down。切替は Mapper 接続時に Toggle へ差し替え可 --- */
			{
				ActionMapping mapping = MakeDown(EnAction::Sprint);
				mapping.AddBinding(PhysicalBinding::Keyboard(VK_SHIFT));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonLB3));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakeDown(EnAction::Crouch);
				mapping.AddBinding(PhysicalBinding::Keyboard(VK_CONTROL));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonB));
				context.AddOrReplace(mapping);
			}

			/* --- 回復は長押し --- */
			{
				ActionMapping mapping = MakeHold(EnAction::Heal, HoldTrigger::DEFAULT_HOLD_SECONDS);
				mapping.AddBinding(PhysicalBinding::Keyboard('H'));
				mapping.AddBinding(PhysicalBinding::Keyboard('4'));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonDown));
				context.AddOrReplace(mapping);
			}

			return context;
		}


		InputMappingContext CreateUIContext()
		{
			/* --- UI 用の割り当てを作る。--- */
			InputMappingContext context;

			{
				ActionMapping mapping = MakePressed(EnAction::Confirm);
				mapping.AddBinding(PhysicalBinding::Keyboard(VK_RETURN));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonA));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::MenuCancel);
				mapping.AddBinding(PhysicalBinding::Keyboard(VK_ESCAPE));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonB));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::MenuUp);
				mapping.AddBinding(PhysicalBinding::Keyboard('W'));
				mapping.AddBinding(PhysicalBinding::Keyboard(VK_UP));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonUp));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::MenuDown);
				mapping.AddBinding(PhysicalBinding::Keyboard('S'));
				mapping.AddBinding(PhysicalBinding::Keyboard(VK_DOWN));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonDown));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::MenuLeft);
				mapping.AddBinding(PhysicalBinding::Keyboard('A'));
				mapping.AddBinding(PhysicalBinding::Keyboard(VK_LEFT));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonLeft));
				context.AddOrReplace(mapping);
			}
			{
				ActionMapping mapping = MakePressed(EnAction::MenuRight);
				mapping.AddBinding(PhysicalBinding::Keyboard('D'));
				mapping.AddBinding(PhysicalBinding::Keyboard(VK_RIGHT));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonRight));
				context.AddOrReplace(mapping);
			}
			/* 前のタブ。キーボード Q とパッド LB。*/
			{
				ActionMapping mapping = MakePressed(EnAction::PrevTab);
				mapping.AddBinding(PhysicalBinding::Keyboard('Q'));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonLB1));
				context.AddOrReplace(mapping);
			}
			/* 次のタブ。キーボード E とパッド RB。*/
			{
				ActionMapping mapping = MakePressed(EnAction::NextTab);
				mapping.AddBinding(PhysicalBinding::Keyboard('E'));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonRB1));
				context.AddOrReplace(mapping);
			}
			/* 選択中の項目を初期化。キーボード R とパッド Y。*/
			{
				ActionMapping mapping = MakePressed(EnAction::ResetOption);
				mapping.AddBinding(PhysicalBinding::Keyboard('R'));
				mapping.AddBinding(PhysicalBinding::PadButton(nsK2EngineLow::enButtonY));
				context.AddOrReplace(mapping);
			}

			return context;
		}
	}
}
