#pragma once
#include "Src/Input/Device/KeyboardDevice.h"
#include "Src/Input/Device/MouseDevice.h"
#include "Src/Input/Device/GamePadDevice.h"
#include "Src/Input/CursorLocker/CursorLocker.h"
#include "Src/Input/Context/InputMappingContext.h"
#include "Src/Input/Modifier/DeadZoneModifier.h"
#include "Src/Input/Modifier/SensitivityModifier.h"
#include "Src/Input/Modifier/InvertAxisModifier.h"
#include "Src/Input/Trigger/IInputTrigger.h"
#include "Src/Input/EnAction.h"
#include <array>
#include <memory>

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   InputMapper.h
		 * @brief  Context を評価し、論理アクションと移動／視点軸を返す。
		 * @details Device 更新 → CursorLocker → 物理 OR → Trigger → 軸合成。
		 *          Trigger 生成は Trigger::Create の関数ポインタ表。
		 *          物理押下は kind 表 + IInputDevice::IsPressed。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class InputMapper
		{
		public:
			static constexpr int DEVICE_COUNT = 3;
			static constexpr int DEVICE_INDEX_KEYBOARD = 0;
			static constexpr int DEVICE_INDEX_MOUSE = 1;
			static constexpr int DEVICE_INDEX_GAMEPAD = 2;
			static constexpr int DEVICE_INDEX_INVALID = -1;
			static constexpr int ACTION_COUNT = static_cast<int>(EnAction::Count);

			/**
			 * @brief Trigger 生成関数の型。各 Trigger::Create を指す。
			 */
			using TriggerCreator = std::unique_ptr<IInputTrigger>(*)(const ActionMapping& mapping);
			static constexpr int TRIGGER_CREATOR_COUNT = 4; //! EnTriggerKind の数と一致させること。

		public:
			/* コンストラクタとデストラクタ。*/
			InputMapper();
			~InputMapper() = default; //! 未継承のため virtual は不要。


		public:
			/**
			 * @brief 1フレーム分の評価。
			 * @param deltaTime Hold などに渡す経過秒。
			 */
			void Update(float deltaTime);

			/**
			 * @brief Gameplay Context のパッド割当を差し替え、必要なら Trigger を作り直す。
			 * @param action 論理アクション。
			 * @param button 新しいパッドボタン。
			 * @return 対象アクションが無ければ false。
			 * @details Keyboard / Mouse は残す。
			 *          空きボタンならそのまま。他操作が使っていれば入れ替え。
			 *          自分に旧ボタンが無いときは他操作を未割当にして奪う。
			 */
			bool RemapPadButton(EnAction action, nsK2EngineLow::EnButton button);

			/**
			 * @brief Gameplay Context のパッド割当を1つ返す。
			 * @param action 論理アクション。
			 * @param outButton 見つかったパッドボタン。
			 * @return PadButton が無ければ false。
			 */
			bool TryGetPadButton(EnAction action, nsK2EngineLow::EnButton& outButton) const;

			/**
			 * @brief Gameplay Context を既定割り当てに戻し、Trigger を作り直す。
			 */
			void ResetGameplayToDefault();

			/**
			 * @brief 指定パッドボタンを持っている操作を1つ探す。
			 * @return 見つかれば true。
			 */
			bool TryFindActionByPadButton(nsK2EngineLow::EnButton button, EnAction& outAction) const;

			/**
			 * @brief 評価に使う Context を差し替える。
			 * @param context 所有は呼び出し側。nullptr なら全アクション不成立。
			 */
			void SetContext(const InputMappingContext* context);

			/**
			 * @brief 揺れ率を設定。
			 * @param visible ゆれ値。
			 */
			inline void SetCursorVisible(bool visible)
			{
				cursorLocker_.SetCursorVisible(visible);
			}

			/**
			 * @brief ゲームプレイ用 Context を有効にする。
			 */
			void UseGameplayContext();

			/**
			 * @brief UI 用 Context を有効にする。
			 */
			void UseUIContext();

			/**
			 * @brief 視点用カーソルロックの ON/OFF。
			 * @param enable ゲームプレイ中は true、ポーズ中は false を想定。
			 */
			void SetCursorLocked(bool enable);

			/**
			 * @brief このフレームでアクションが成立しているか。
			 * @param action 論理操作。
			 * @return Trigger の結果。未登録なら false。
			 */
			bool IsActionActive(EnAction action) const;
			//! 論理操作に割り当てられた入力が押され続けているかを返す。
			bool IsActionHeld(EnAction action) const;
			//! 成立した組み合わせ入力を記録し、構成ボタンの単独操作を抑止する。
			void ConsumePadChord(EnAction action);

			/**
			 * @brief 移動ベクトル。X=左右(右+) Y=前後(前+)。おおむね -1〜1。
			 */
			Vector2 GetMoveAxis() const;

			/**
			 * @brief 視点ベクトル。マウスΔと右スティックを合成した結果。
			 */
			Vector2 GetLookAxis() const;

			/**
			 * @brief UI 用のスプライト空間カーソル位置。
			 */
			Vector2 GetCursorSpritePos() const;

			/**
			 * @brief パッド視点感度を差し替える。
			 */
			inline void SetPadLookSensitivity(float scale)
			{
				padLookSensitivity_.SetScale(scale);
			}

			/**
			 * @brief マウス視点感度を差し替える。
			 */
			inline void SetMouseLookSensitivity(float scale)
			{
				mouseLookSensitivity_.SetScale(scale);
			}

			/**
			 * @brief 視点の軸反転を差し替える。
			 */
			inline void SetLookInvert(bool invertX, bool invertY)
			{
				lookInvert_.SetInvertX(invertX);
				lookInvert_.SetInvertY(invertY);
			}

			/**
			 * @brief InputMapper のインスタンスを取得する。
			 * @return InputMapper のインスタンス。
			 */
			inline static InputMapper& GetInputManager()
			{
				/** シングルトンとして扱う。呼び出し側で所有する。
*/ 				static InputMapper instance;
				return instance;
			}


		private:
			/**
			 * @brief Context の表から Trigger を作り直す。
			 */
			void RebuildTriggers();

			/**
			 * @brief パッド割当だけ差し替える（Trigger は作り直さない）。
			 * @param action 対象。
			 * @param button 新しいボタン。
			 */
			void SetPadButtonOnly(EnAction action, nsK2EngineLow::EnButton button);

			/**
			 * @brief パッド割当だけ外す（Trigger は作り直さない）。
			 * @param action 対象。
			 */
			void ClearPadButtonOnly(EnAction action);

			/**
			 * @brief 指定ボタンを、除外する操作以外から外す。
			 * @param button 外すボタン。
			 * @param keepAction 残す操作。
			 */
			void ClearPadButtonFromOthers(nsK2EngineLow::EnButton button, EnAction keepAction);


			/**
			 * @brief ActionMapping から Trigger を1つ作る。
			 */
			std::unique_ptr<IInputTrigger> CreateTrigger(const ActionMapping& mapping);

			/**
			 * @brief 1つの PhysicalBinding がいま押されているか。
			 */
			bool IsPhysicalPress(const PhysicalBinding& binding) const;
			//! ボタンが消費済みの組み合わせ入力に含まれているかを返す。
			bool IsConsumedPadButton(const PhysicalBinding& binding) const;
			PhysicalBinding consumedPadChord_; //! 組み合わせ操作に使用中のパッド入力。

			/**
			 * @brief 割り当てに書かれた bindings のいずれかか。
			 */
			bool IsMappingPressed(const ActionMapping& mapping) const;

			/**
			 * @brief 移動・視点軸を合成する。
			 */
			void RebuildAxes();


		private:
			KeyboardDevice keyboard_; //! キーボードの情報。
			MouseDevice mouse_; //! マウスの情報。
			GamePadDevice gamePad_; //! パッドの情報。
			std::array<IInputDevice*, DEVICE_COUNT> devices_{}; //! デバイスの配列。DEVICE_INDEX_* でアクセスする。

			CursorLocker cursorLocker_; //! 視点用カーソルロック。Update() で MouseDevice に視点Δを書き込む。

			InputMappingContext gameplayContext_; //! ゲームプレイ用 Context。所有は InputMapper。
			InputMappingContext uiContext_; //! UI 用 Context。所有は InputMapper。
			const InputMappingContext* activeContext_ = nullptr; //! 現在有効な Context。所有は呼び出し側。

			std::array<std::unique_ptr<IInputTrigger>, ACTION_COUNT> triggers_{}; //! Trigger の配列。アクション番号でアクセスする。nullptr なら未登録。
			std::array<bool, ACTION_COUNT> actionActive_{}; //! このフレームでアクションが成立しているか。Trigger の結果を保持する。

			DeadZoneModifier moveDeadZone_; //! 左スティックのデッドゾーン。
			DeadZoneModifier lookDeadZone_; //! 右スティックのデッドゾーン。
			SensitivityModifier moveSensitivity_; //! 左スティックの感度。
			SensitivityModifier padLookSensitivity_; //! 右スティックの感度。
			SensitivityModifier mouseLookSensitivity_; //! マウス視点感度。
			InvertAxisModifier lookInvert_;

			Vector2 moveAxis_ = Vector2::Zero; //! 左スティック＋キーボードの移動軸。X=左右(右+) Y=前後(前+)。おおむね -1〜1。
			Vector2 lookAxis_ = Vector2::Zero; //! 右スティック＋マウスの視点軸。X=左右(右+) Y=上下(下+)。おおむね -1〜1。	


		private:
			/**
			 * @brief EnTriggerKind 順の生成表。定義は .cpp。
			 */
			static const TriggerCreator TRIGGER_CREATORS[];
		};
	}
}