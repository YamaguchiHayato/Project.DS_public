#pragma once
#include "Src/Event/GameEvent.h"
#include "Src/Effect/EffectList.h"
#include "Src/Effect/EffectListener.h"
#include "Src/Scene/IScene.h"
#include "Src/Item/PickupSpawner.h"

namespace nsApp
{
	namespace nsActor
	{
		class Player;
		class Stage;
		class CommonEnemy;
	}

	namespace nsUI
	{
		class InGameHud;
		class PauseUI;
	}

	namespace nsEvent    { class EventBus; }		//! 前方宣言。
	namespace nsRule     { class ResolveGameWinner; }	//! 前方宣言。
	namespace nsDirector { class EnemyDirector; }	//! 前方宣言。

	namespace nsScene
	{
		/**
		 * @file   InGameScene.h
		 * @brief  本編(ソロ)シーン。プレイヤー・敵・ステージ・進行を束ねる合成ルート。
		 *         肥大化を防ぐため、実際のゲームロジックは各システム(Player/EnemyDirector/
		 *         ResolveGameWinner 等の GameObject)側に持たせ、ここは生成と一人称カメラ追従に徹する。
		 * @author Izumida Kiryu
		 * @date   2026/08/20
		 */
		/*
		 * IScene はシーンとしての役目、IGameEventListener は通知の購読者としての役目。
		 * 撃破数を数えるために EventBus を購読する必要があり、購読者は
		 * IGameEventListener を継承していないとバスへ登録できないため、
		 * 役割の異なるインターフェースを2つ実装している(状態を持つ基底の多重継承ではない)。
		 */
		class InGameScene : public IScene, public nsEvent::IGameEventListener
		{
		public:
			/* コンストラクタとデストラクタ。*/
			InGameScene() = default;
			virtual ~InGameScene();


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;


		private:
			enum class EnPhase
			{
				Intro,
				Playing,
				Cleared,
				Died,
			};

			void UpdateIntro(float fDeltaTime);
			void UpdateIntroCamera();
			void BeginEnding(bool bWon);
			void UpdateEnding(float fDeltaTime);
			void PlayCinematicSound(int iSoundKind);

			/**
			 * @brief カメラのニア・ファーを設定する。
			 */
			void InitCamera();

			/**
			 * @brief 一人称カメラをプレイヤーの目の位置・視線へ追従させる。
			 */
			void UpdateCamera();

			/**
			 * @brief 一人称と三人称を切り替える入力を処理する(デバッグ用)。
			 *        マルチで他プレイヤーから見たときの姿(銃を持った体)を、その場で確認するためのもの。
			 */
			void UpdateViewModeSwitch();

			/**
			 * @brief セーフルーム到達を通知し、勝敗が確定したら決着演出を始める。
			 */
			void UpdateResultJudge();

			/**
			 * @brief ポーズからタイトルへ戻る。Loading（戻り用）へ即切替する。
			 */
			void BeginReturnToTitle();

			/**
			 * @brief 本編のオブジェクト・UI・描画登録をすべて片付ける（何度呼んでも安全）。
			 */
			void TearDownWorld();

			/**
			 * @brief カメラ演出終了後に HUD / Pause / InGameUI を用意する（二重生成しない）。
			 */
			void EnsureGameplayUi();

			/**
			 * @brief HPバー・武器枠へ現在のプレイヤー状態を通知して反映する。
			 */
			void PushGameplayUiNotify();

			/**
			 * @brief 敵ディレクターを Playing 後に用意する（Intro 中の一括 NewGO 固まり防止）。
			 */
			void EnsureEnemyDirector();


		public:
			/**
			 * @brief 通知を受け取り、戦績(撃破数)を数える。
			 * @param stEvent 受け取った通知。
			 */
			void OnGameEvent(const nsEvent::GameEvent& stEvent) override;


		private:
			/**
			 * @brief 操作キャラを生成する。
			 */
			void CreatePlayer();

			/**
			 * @brief 配置表を読んで、ステージ全体へ銃と物資を撒く。
			 * @details 床に合わせるレイを使うので、ステージの当たり判定を登録してから呼ぶ。
			 */
			void SpawnPickups();


		private:
			nsActor::Player* pPlayer_ = nullptr;			//! プレイヤー。
			nsActor::Stage* pStage_ = nullptr;			//! ステージ。
			ModelRender stGroundModel_;				//! 地面。
			PhysicsStaticObject stGroundCollider_;		//! 地面の静的コライダ(キャラクターが接地・衝突するために必要)。
			nsDirector::EnemyDirector* pEnemyDirector_ = nullptr;	//! 敵の湧き係。CommonEnemy を時間・上限で湧かせる。

			Vector3 vSafeRoomPos_ = { -185.0f, -123.0f, -65000.0f };	//! 最後の格納庫の奥にある小部屋の床。
			float fSafeRoomRadius_ = 150.0f;	//! セーフルーム到達判定の半径(水平)。
			ModelRender stSafeRoomModel_;			//! ゴールの目印。
			EnPhase enPhase_ = EnPhase::Intro;
			float fPhaseTime_ = 0.0f;
			Vector3 vEndingCameraStart_ = Vector3::Zero;
			Vector3 vEndingTargetStart_ = Vector3::Zero;
			SpriteRender stCinematicOverlay_;
			FontRender stCinematicCaption_;
			FontRender stSkipHint_;
			bool bDrawIntroText_ = false;
			SoundSource* pCinematicSound_ = nullptr;

			nsEvent::EventBus* pEventBus_ = nullptr;		//! イベントバス(発行/購読の仲介)。
			nsRule::ResolveGameWinner* pGameRule_ = nullptr;		//! 勝敗管理(バスを購読)。
			bool bReachPublished_ = false;	//! セーフルーム到達を発行済みか。

			nsUI::InGameHud* pHud_ = nullptr;			//! HUD(HP/弾/目標/クロスヘア/ダウン表示)。
			bool bPrevViewKey_ = false;		//! 前フレームの視点切り替えキー押下。
			bool bIsThirdPersonView_ = false;	//! 三人称(他人から見た姿)で表示しているか。
			int iKillCount_ = 0;			//! この試合での撃破数。
			float fPlayTime_ = 0.0f;		//! この試合の経過時間(秒)。
			float fBaseViewAngle_ = 0.0f;	//! 覗き込みの倍率を掛ける前の、もとの画角。
			nsEffect::EffectList stEffectList_;			//! エフェクトの登録・再生・寿命管理。
			nsEffect::EffectListener stEffectListener_;		//! 通知を購読してエフェクトを再生する係。
			nsUI::PauseUI* pPauseUI_ = nullptr; //! ポーズメニュー。Esc で出して戻る／オプション／タイトルへ。
			nsItem::PickupSpawner stPickupSpawner_; //! 配置表を読んで銃と物資を撒く係。
		};
	}
}
