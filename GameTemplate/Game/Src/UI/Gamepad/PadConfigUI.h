#pragma once
#include "Src/UI/Option/OptionCanvas.h"
#include "Src/UI/Gamepad/GamepadIconPaths.h"
#include "Src/UI/Gamepad/PadConfigSlot.h" 
#include "Src/Input/MenuRawInput.h"
#include "Src/Input/InputGuideText.h"

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @file   PadConfigUI.h
		 * @brief  コントローラー設定画面。
		 * @details 中央に本体図、周囲に Option と同じ枠画像の引出スロットを並べる。
		 *          選択中は SELECT_COLOR、非選択は IDLE_COLOR。
		 *          第一版は確認とカーソル移動・戻るまで。割当変更は後で足す。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/26: 新規作成日。
		 * @date   2026/11/27: 継承関数を追加。
		 */
		class PadConfigUI : public IGameObject, public IRender
		{
		public:
			PadConfigUI() = default;
			virtual ~PadConfigUI() = default;

		public:
			/**
			 * @brief キャンバスとアイコンを準備し、入力の種まきをする。
			 * @return 成功なら true。
			 */
			bool Start() override;

			/**
			 * @brief メニュー入力を処理する。
			 */
			void Update() override;

			/**
			 * @brief 暗幕・本体図・引出枠・ガイドを描く。
			 * @param rc 描画コンテキスト。
			 */
			void Render(RenderContext& rc) override;

			/**
			 * @brief 2D描画用。
			 */
			void OnRender2D(RenderContext& rc) override;

			/**
			 * @brief パッドボタンの押下を1つ拾う。
			 * @param outButton 拾えたボタン。
			 * @return どれか押されていれば true。
			 */
			bool TryCapturePadButton(nsK2EngineLow::EnButton& outButton) const;

			/**
			 * @brief スロットの物理ボタンと、押したボタンの操作を入れ替える／移す。
			 * @param slotButton 選んだスロットのボタン。
			 * @param pressedButton 待ち中に押したボタン。
			 * @return 成功なら true。
			 */
			bool ApplySlotSwap(nsK2EngineLow::EnButton slotButton, nsK2EngineLow::EnButton pressedButton);


		public:
			/**
			 * @brief この画面を閉じるか。
			 * @return 閉じるなら true（Option 側が DeleteGO する）。
			 */
			inline bool IsClose() const
			{
				return close_;
			}


		private:
			/**
			 * @brief 開放直後の押しっぱなしを was* に記録する。
			 */
			void SeedEdges();

			/**
			 * @brief 上下・戻るを処理する。
			 */
			void UpdateMenuInput();

			/**
			 * @brief 中央のコントローラ本体を Update する（Draw は Render 末尾）。
			 */
			void PlaceController();

			/**
			 * @brief 全スロットの枠・文字・アイコン位置を用意する。
			 * @param rc 文字描画用。
			 */
			void DrawSlots(RenderContext& rc);

			/**
			 * @brief アイコン Sprite の位置と乗算色を更新する。
			 * @param icon 種別。
			 * @param center 中心。
			 * @param selected 選択中なら明るくする。
			 */
			void PlaceIcon(GamepadIconPaths::EnIcon icon, const Vector2& center, bool selected);

			/**
			 * @brief 枠端→折れ点→ボタン中心の直角L字と先端ドットを描く。
			 * @param rc 描画コンテキスト。
			 * @param slot スロット。
			 * @param selected 選択中なら太く明るくする。
			 */
			void QueueLeaderLines(RenderContext& rc, const PadConfigSlot& slot, bool selected);

			/**
			 * @brief 軸平行の線分を1本描く（white.dds の lineSprite_）。
			 * @param thickness 線の太さ（選択 2.5 / 非選択 1.5）。
			 */
			void QueueAxisLine(RenderContext& rc, const Vector2& from, const Vector2& to, const Vector4& color, float thickness);

			/**
			 * @brief B/Esc を処理する。
			 * @return 処理したら true（このフレームは他の入力をやめる）。
			 * @details 待ち中なら待ち解除、通常なら画面を閉じる。
			 */
			bool HandleCancel();


		private:
			nsInput::InputGuideText normalGuide_;	//! 通常時の操作ガイド。
			nsInput::InputGuideText waitingGuide_;	//! 割当待ち中の操作ガイド。
			Sprite dimSprite_; //! 全画面の暗い幕（white.dds）。
			Sprite lineSprite_;	//! 引き出し線用（white.dds）。
			Texture dimTexture_;//! 全画面の暗い幕（white.dds）。
			OptionCanvas canvas_; //! Option と同じ枠・文字。
			GamepadIconPaths icons_; //! gamepad DDS。この画面の寿命に合わせる。
			MenuEdge edges_{}; //! 今フレームの上下／決定／戻る。
			int cursor_ = 0; //! 選んでいるスロット。
			bool close_ = false;//! 閉じ要求。

			/* --- エッジ検出用（PollSimpleMenuEdges に渡す）--- */
			bool wasW_ = false;
			bool wasS_ = false;
			bool wasEnter_ = false;
			bool wasEscape_ = false;
			bool wasPadUp_ = false;
			bool wasPadDown_ = false;
			bool wasPadA_ = false;
			bool wasPadB_ = false;

			/* 列移動用（A/D・←→・パッド左右・スティック左右）。*/
			bool wasKeyLeft_ = false;
			bool wasKeyRight_ = false;
			bool wasPadLeft_ = false;
			bool wasPadRight_ = false;

			bool waiting_ = false; //! 次のパッド入力を待っているか。
			bool wasConfirmHeld_ = false; //! 決定を離してからキャプチャ開始するためのゲート。
			bool wasWaitingEsc_ = false; //! 待ち中キャンセル（Esc）用。
			bool wasResetKey_ = false; //! R 初期化用。
		};
	}
}