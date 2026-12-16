#pragma once
#include <array>
#include <memory>
#include "ChamberAnimator.h"
#include "DifficultyVisualBank.h"
#include "Src/Data/Status/DifficultySetting.h"
#include "Src/UI/InGame/UIBase.h"
#include "Src/UI/Difficulty/Lunatic/LunaticConfirmEffect.h"

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @file    DifficultySelectUI.h
		 * @brief   6連シリンダー拡大レイアウト型の難易度選択 UI の宣言。
		 * @details 6穴シリンダー画像を拡大配置して回転させ、選択中の難易度に応じた色で発光させる。
		 *          共有データ（DifficultyVisualBank）と穴内アニメーション（ChamberAnimator）を連携し、
		 *          12時（センター）の 1 穴だけを際立たせて表示する。
		 * @author  Yamaguchi Hayato
		 * @date    2026/12/11: 新規作成日。
		 * @date    2026/12/12: フライウェイトパターンを導入。
		 */
		class DifficultySelectUI : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			DifficultySelectUI() = default;
			virtual ~DifficultySelectUI() = default;


		public:
			/**
			 * @brief  初期化処理。全 UI レイヤーと共有バンク・穴内アニメーターを構築する。
			 * @return 初期化が正常に完了したら true。
			 */
			bool Start() override;

			/**
			 * @brief 毎フレームの更新処理。入力受付・シリンダー回転補間・決定暗転・開始フェードを進める。
			 */
			void Update() override;

			/**
			 * @brief 描画処理。構築済みの UICanvas を通じて全レイヤーを画面へ描画する。
			 * @param rc 描画に使用するレンダーコンテキスト。
			 */
			void Render(RenderContext& rc) override;


		public:
			/**
			 * @brief  決定後の暗転演出まで完了し、次シーンへ遷移してよいかを取得する。
			 * @return 遷移可能なら true。
			 */
			inline bool IsDecided() const
			{
				return isDecided_;
			}

			/**
			 * @brief  キャンセル入力によりメニューへ戻してよいかを取得する。
			 * @return キャンセルされていれば true。
			 */
			inline bool IsCancelled() const
			{
				return isCancelled_;
			}

			/**
			 * @brief  現在選択中の難易度を取得する。
			 * @return 選択中の EnDifficulty。
			 */
			inline nsData::EnDifficulty GetSelectedDifficulty() const
			{
				return static_cast<nsData::EnDifficulty>(selectedIndex_);
			}


		private:
			/**
			 * @brief 最背面の背景暗幕レイヤーを構築する。
			 */
			void CreateBackground();

			/**
			 * @brief 拡大配置して回転させる 6 穴シリンダー本体を構築する。
			 */
			void CreateCylinder();

			/**
			 * @brief 12時の穴以外を減光する半透明シェード（左・右・下）を構築する。
			 */
			void CreateDimShades();

			/**
			 * @brief 12時の穴内部で難易度ごとの演出を行うアニメーションパーツを構築する。
			 */
			void CreateChamberAnimation();

			/**
			 * @brief 下部の小見出し・難易度名・左右矢印・説明テキストを構築する。
			 */
			void CreateInfoTexts();

			/**
			 * @brief 画面全体のフェードイン・フェードアウト用黒幕を構築する。
			 */
			void CreateFadeOverlay();

			/**
			 * @brief 初期選択難易度の共有データをバンクから取得し、初期角度と初期カラーを反映する。
			 */
			void InitializeState();

			/**
			 * @brief キーボード・ゲームパッドの入力を読み取り、左右回転・決定・キャンセルを処理する。
			 */
			void UpdateInput();

			/**
			 * @brief 選択難易度を左右へ 1 ステップ進め、端では反対側へループさせる。
			 * @param dir 移動方向（-1: 左 / +1: 右）。
			 */
			void StepSelection(int dir);

			/**
			 * @brief シリンダーの回転角度・発光色・12時穴内アニメーションを更新する。
			 */
			void UpdateCarousel();

			/**
			 * @brief 決定後の暗転演出を進め、完了時に決定フラグを立てる。
			 */
			void UpdateLoadSequence();

			/**
			 * @brief 下部の難易度名と説明テキストを共有データから更新し、中央揃え座標を再計算する。
			 */
			void RefreshInfoText();

			/**
			 * @brief Lunatic 選択中のテキストグリッチ演出（X座標ずらし・赤明滅）を更新する。
			 */
			void UpdateLunaticTextGlitch();

			/**
			 * @brief 決定演出中に下部テキスト類が画面に残らないよう表示位置・色を制御する。
			 * @param visible 通常表示するなら true、吸い込み中・演出中は隠すなら false。
			 * @param scale   吸い込み中の縮小率（0.0～1.0）。
			 */
			void SetInfoTextsHiddenForConfirm(bool visible, float scale);


		private:
			static constexpr int DIFFICULTY_COUNT = static_cast<int>(nsData::EnDifficulty::enCount);	//!< 難易度の総数（4）。
			static constexpr int SHADE_COUNT = 3;														//!< 12時以外を減光するシェード数（左・右・下）。

			std::unique_ptr<UICanvas> pCanvas_;							//!< 全 UI パーツを統括する親キャンバス。
			ImageUI* pBgImage_ = nullptr;								//!< 最背面に敷く背景暗幕。
			ImageUI* pCylinderImage_ = nullptr;							//!< 選択難易度色に光りながら回転する 6 穴シリンダー本体。
			std::array<ImageUI*, SHADE_COUNT> dimShades_{};				//!< 12時の穴以外を暗く抑える半透明シェード。
			StringUI* pSubLabelText_ = nullptr;							//!< 難易度名上の小見出し（「DIFFICULTY」）。
			StringUI* pTitleText_ = nullptr;							//!< 選択中の難易度名テキスト。
			StringUI* pDescText_ = nullptr;								//!< 選択中の難易度説明テキスト。
			StringUI* pLeftArrowText_ = nullptr;						//!< 左切り替え矢印テキスト（<）。
			StringUI* pRightArrowText_ = nullptr;						//!< 右切り替え矢印テキスト（>）。
			ImageUI* pFadeImage_ = nullptr;								//!< フェードイン・アウト用の全画面黒幕。
			ImageUI* pLunaticCylinderImage_ = nullptr;					//!< Lunatic 選択中用の茨付き 6 穴シリンダー本体。

			std::unique_ptr<LunaticConfirmEffect> pLunaticConfirm_;		//!< Lunatic 決定後の特殊演出担当。
			std::unique_ptr<DifficultyVisualBank> pVisualBank_;		//!< 難易度ごとの共有データを管理するバンク（Flyweight）。
			std::shared_ptr<const DifficultyVisualData> pCurrentData_;	//!< 現在選択中難易度の共有データ（読むだけ）。
			std::unique_ptr<ChamberAnimator> pChamberAnimator_;			//!< 12時穴内の難易度別アニメーション担当。

			int selectedIndex_ = static_cast<int>(nsData::EnDifficulty::enEasy);	//!< 現在選択中の難易度インデックス（初期値: Easy）。
			float deltaTime_ = 0.0f;									//!< クランプ済みのフレーム経過時間（秒）。
			float currentAngle_ = 0.0f;									//!< 現在の基準回転角（ラジアン）。
			float startAngle_ = 0.0f;									//!< 補間開始時の回転角（ラジアン）。
			float targetAngle_ = 0.0f;									//!< 補間目標の回転角（ラジアン）。
			float angleDiff_ = 0.0f;									//!< 回転方向を反映した目標までの差分角（ラジアン）。
			float rotateTimer_ = 0.0f;									//!< 回転補間の経過時間（秒）。
			float rotateEase_ = 0.0f;									//!< 現在の回転イージング係数（0.0～1.0）。
			float currentRotateDuration_ = 0.24f;						//!< 今回の回転ステップの所要時間（秒）。
			bool isRotating_ = false;									//!< 回転補間中かどうか。

			float activeSlotAngle_ = 0.0f;								//!< 現在選択中穴の基準角からの相対角度（ラジアン）。
			float chamberFocus_ = 1.0f;									//!< 現在選択中穴の 12 時位置への接近度（0.0～1.0）。
			Vector2 chamberCenter_ = Vector2::Zero;						//!< 現在選択中穴の中心スクリーン座標（px）。
			Quaternion cylinderRot_ = Quaternion::Identity;				//!< シリンダー本体へ適用する Z 軸回転クォータニオン。

			Vector4 currentCylinderColor_ = Vector4::White;				//!< 現在のシリンダー発光色。
			Vector4 startCylinderColor_ = Vector4::White;				//!< 補間開始時のシリンダー発光色。
			Vector4 targetCylinderColor_ = Vector4::White;				//!< 補間目標のシリンダー発光色。

			float fadeAlpha_ = 1.0f;									//!< 開始フェード幕の不透明度（1.0→0.0）。
			bool isLoadingSeq_ = false;									//!< 決定後の暗転演出中かどうか。
			float loadSeqTimer_ = 0.0f;									//!< 決定演出の経過時間（秒）。
			bool isDecided_ = false;									//!< 決定演出が完了したかどうか。
			bool isCancelled_ = false;									//!< キャンセル入力されたかどうか。

			bool stickUp_ = false;										//!< ゲームパッド左スティック上入力（参照渡し受信用）。
			bool stickDown_ = false;									//!< ゲームパッド左スティック下入力（参照渡し受信用）。
			bool stickLeft_ = false;									//!< ゲームパッド左スティック左入力（参照渡し受信用）。
			bool stickRight_ = false;									//!< ゲームパッド左スティック右入力（参照渡し受信用）。
			bool trgLeft_ = false;										//!< 左入力のトリガー判定結果。
			bool trgRight_ = false;										//!< 右入力のトリガー判定結果。
			bool trgEnter_ = false;										//!< 決定入力のトリガー判定結果。
			bool trgCancel_ = false;									//!< キャンセル入力のトリガー判定結果。
			bool wasLeft_ = false;										//!< 左入力の前フレーム押下状態。
			bool wasRight_ = false;										//!< 右入力の前フレーム押下状態。
			bool wasEnter_ = false;										//!< 決定入力の前フレーム押下状態。
			bool wasCancel_ = false;									//!< キャンセル入力の前フレーム押下状態。
			bool isLunaticConfirmSeq_ = false;							//!< Lunatic 特殊決定演出中かどうか。

			float titleBaseX_ = 0.0f;									//!< 難易度名テキストの中央揃え基準 X 座標（px）。
			float descBaseX_ = 0.0f;									//!< 説明文テキストの中央揃え基準 X 座標（px）。
			float glitchTimer_ = 0.0f;									//!< Lunatic テキストグリッチ用の経過タイマー（秒）。
			float suctionRotRad_ = 0.0f;								//!< 吸い込み時の渦巻き回転角（ラジアン）。
		};
	}
}