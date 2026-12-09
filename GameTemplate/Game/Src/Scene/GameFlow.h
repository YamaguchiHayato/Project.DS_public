#pragma once
/**
 * @file   GameFlow.h
 * @brief  シーンの生成と切り替えを管理するクラス。
 * @author Yamaguchi Hayato
 * @date   2026/08/18
 */

#include <functional>
#include <unordered_map>
#include "Src/Scene/IScene.h"

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @enum EnLoadingExit
		 * @brief LoadingScene の行き先。
		 */
		enum class EnLoadingExit : uint8_t
		{
			InGame,	//! 本編へ（通常の読み込み）。
			Title,	//! タイトルへ（ポーズからの戻り。読み込みはしない）。
		};

		class GameFlow : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			GameFlow() = default;
			virtual ~GameFlow() = default;


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;


		public:
			/**
			 * @brief シーンを切り替える。
			 * @param enSceneID 切り替え先のシーンID。
			 */
			inline void ChangeScene(EnSceneID enSceneID)
			{
				/* 次フレームで反映する切替先を予約。*/
				enReserveSceneID_ = enSceneID;
				enReserveDebugSceneID_ = EnDebugSceneID::None;
			}

			/**
			 * @brief シーンを今フレームで切り替える（予約して即 Apply）。
			 * @param enSceneID 切り替え先のシーンID。
			 */
			inline void ChangeSceneNow(EnSceneID enSceneID)
			{
				enReserveSceneID_ = enSceneID;
				enReserveDebugSceneID_ = EnDebugSceneID::None;
				ApplyReservedSceneChange();
			}

			/**
			 * @brief LoadingScene 終了後の行き先を設定する。
			 * @param enExit 本編またはタイトル。
			 */
			inline void SetLoadingExit(EnLoadingExit enExit)
			{
				enLoadingExit_ = enExit;
			}

			/**
			 * @brief LoadingScene 終了後の行き先を取得する。
			 */
			inline EnLoadingExit GetLoadingExit() const
			{
				return enLoadingExit_;
			}

			/**
			 * @brief シーンを切り替える。
			 * @param enSceneID 切り替え先のシーンID。
			 * @param enDebugSceneID 切り替え先のDebugシーンID。
			 */
			inline void ChangeScene(EnSceneID enSceneID, EnDebugSceneID enDebugSceneID)
			{
				/* Debug配下の切替先を予約。*/
				enReserveSceneID_ = enSceneID;
				enReserveDebugSceneID_ = enDebugSceneID;
			}

			/**
			 * @brief 直近の試合結果(勝ち=true)を記録する。ResultScene へ渡す受け皿。
			 * @param bWon 勝利したら true。
			 */
			inline void SetMatchWon(bool bWon)
			{
				/* 勝敗を保持する。*/
				bMatchWon_ = bWon;
			}

			/**
			 * @brief 直近の試合の戦績を記録する。ResultScene へ渡す受け皿。
			 * @param iKillCount 撃破数。
			 * @param fClearTime かかった時間(秒)。
			 */
			inline void SetMatchRecord(int iKillCount, float fClearTime)
			{
				iMatchKillCount_ = iKillCount;
				fMatchClearTime_ = fClearTime;
			}

			/**
			 * @brief 直近の試合の撃破数を取得する。
			 * @return 撃破数。
			 */
			inline int GetMatchKillCount() const
			{
				/* 記録した撃破数を返す。*/
				return iMatchKillCount_;
			}

			/**
			 * @brief 直近の試合にかかった時間を取得する。
			 * @return かかった時間(秒)。
			 */
			inline float GetMatchClearTime() const
			{
				/* 記録した時間を返す。*/
				return fMatchClearTime_;
			}

			/**
			 * @brief 直近の試合結果を取得する。
			 * @return 勝利していたら true。
			 */
			inline bool IsMatchWon() const
			{
				/* 保持した勝敗を返す。*/
				return bMatchWon_;
			}


		private:
			/**
			 * @brief シーン生成関数の型。
			 * @param pGameFlow シーン切替用のポインタ。
			 * @return 生成されたシーンのポインタ。
			 */
			using SceneCreateFunction = std::function<IScene* (GameFlow*)>;

			/**
			 * @brief シーン生成関数を登録する。
			 */
			void RegisterSceneFactory();

			/**
			 * @brief 予約されたシーン切替を反映する。
			 */
			void ApplyReservedSceneChange();

			/**
			 * @brief シーン切替用のキーを生成する。
			 * @param enSceneID SceneID。
			 * @param enDebugSceneID DebugシーンID。
			 * @return 生成されたキー。
			 */
			uint32_t MakeSceneKey(EnSceneID enSceneID, EnDebugSceneID enDebugSceneID) const;

			/**
			 * @brief 指定したシーン型の生成関数をファクトリへ登録する。
			 * @tparam TScene 生成するシーンクラス（IScene 派生）。
			 * @param enSceneID シーンID。
			 * @param enDebugSceneID デバッグシーンID。
			 * @param pSceneName ゲームオブジェクト名。
			 * @details NewGO と SetGameFlow の定型を 1 箇所にまとめる。優先度は 0（既存と同じ）。
			 */
			template <class TScene>
			void RegisterScene(EnSceneID enSceneID, EnDebugSceneID enDebugSceneID, const char* pSceneName)
			{
				/* シーン GO の優先度。既存の NewGO(..., 0, ...) と同じ。*/
				constexpr int GO_PRIORITY_SCENE = 0;

				mapSceneFactory_[MakeSceneKey(enSceneID, enDebugSceneID)] = [pSceneName](GameFlow* pGameFlow) -> IScene*
				{
					TScene* pScene = NewGO<TScene>(GO_PRIORITY_SCENE, pSceneName);
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};
			}


		private:
			std::unordered_map<uint32_t, SceneCreateFunction> mapSceneFactory_;	//! シーン生成関数テーブル。
			IScene* pCurrentScene_ = nullptr; //! 現在のシーン。
			EnSceneID enReserveSceneID_ = EnSceneID::None; //! 予約された通常シーンID。
			EnDebugSceneID enReserveDebugSceneID_ = EnDebugSceneID::None; //! 予約されたDebugシーンID。
			EnLoadingExit enLoadingExit_ = EnLoadingExit::InGame; //! Loading の出口。
			bool bMatchWon_ = false; //! 直近の試合結果(勝ち=true)。ResultSceneへ渡す。
			int iMatchKillCount_ = 0; //! 直近の試合の撃破数。
			float fMatchClearTime_ = 0.0f; //! 直近の試合にかかった時間(秒)。
		};
	}
}