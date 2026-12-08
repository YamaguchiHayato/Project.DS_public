#include "stdafx.h"
#include "GameFlow.h"
#include "InGameScene.h"
#include "Src/Scene/LoadingScene.h"
#include "Src/Scene/TitleScene.h"
#include "Src/Scene/Debug/DebugPlayer.h"
#include "Src/Scene/ResultScene.h"
#include "Src/Scene/WinningLiveScene.h"
#include "Src/Scene/Menu/MenuScene.h"
#include "Src/Scene/Menu/OptionScene.h"
#include "Src/Scene/Debug/DebugEnemyScene.h"
#include "Src/Scene/Debug/DebugSelectScene.h"
#include "Src/Scene/Debug/DebugShootingRangeScene.h"
#include "Src/Scene/BootLogoScene.h"
#include "Src/Scene/ShaderPreloadScene.h"
#include "Src/Debug/MenuSmokeTest.h"

namespace
{
	const uint32_t uSceneShift_ = 8;
}

namespace nsApp
{
	namespace nsScene
	{
		bool GameFlow::Start()
		{
			/* シーン生成関数を登録する。*/
			RegisterSceneFactory();

			/* 通常はシェーダー事前コンパイル。スモーク時はタイトル直で入力経路だけ検証する。*/
			enReserveSceneID_ = nsDebug::IsMenuSmokeTest() ? EnSceneID::Title : EnSceneID::ShaderPreload;
			ApplyReservedSceneChange();
			return true;
		}


		void GameFlow::Update()
		{
			/* 予約が無い場合は何もしない。*/
			if (enReserveSceneID_ == EnSceneID::None)
				return;

			/* 予約されたシーン切替を反映する。*/
			ApplyReservedSceneChange();
		}


		uint32_t GameFlow::MakeSceneKey(EnSceneID enSceneID, EnDebugSceneID enDebugSceneID) const
		{
			/* SceneID と DebugSceneID からキーを作る。*/
			return (static_cast<uint32_t>(enSceneID) << uSceneShift_) | static_cast<uint32_t>(enDebugSceneID);
		}


		void GameFlow::RegisterSceneFactory()
		{
			/* 起動時シェーダー事前コンパイル。*/
			mapSceneFactory_[MakeSceneKey(EnSceneID::ShaderPreload, EnDebugSceneID::None)] = [](GameFlow* pGameFlow) -> IScene*
				{
					ShaderPreloadScene* pScene = NewGO<ShaderPreloadScene>(0, "shaderPreloadScene");
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};

			/* 起動ロゴ。*/
			mapSceneFactory_[MakeSceneKey(EnSceneID::Logo, EnDebugSceneID::None)] = [](GameFlow* pGameFlow) -> IScene*
				{
					BootLogoScene* pScene = NewGO<BootLogoScene>(0, "bootLogoScene");
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};

			/* タイトルシーン。*/
			mapSceneFactory_[MakeSceneKey(EnSceneID::Title, EnDebugSceneID::None)] = [](GameFlow* pGameFlow) -> IScene*
				{
					TitleScene* pScene = NewGO<TitleScene>(0, "titleScene");
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};

			/* メニューシーン。*/
			mapSceneFactory_[MakeSceneKey(EnSceneID::Menu, EnDebugSceneID::None)] = [](GameFlow* pGameFlow) -> IScene*
				{
					MenuScene* pScene = NewGO<MenuScene>(0, "menuScene");
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};

			/* ローディングシーン。*/
			mapSceneFactory_[MakeSceneKey(EnSceneID::Loading, EnDebugSceneID::None)] = [](GameFlow* pGameFlow) -> IScene*
				{
					LoadingScene* pScene = NewGO<LoadingScene>(0, "loadingScene");
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};

			/* オプションシーン。*/
			mapSceneFactory_[MakeSceneKey(EnSceneID::Option, EnDebugSceneID::None)] = [](GameFlow* pGameFlow) -> IScene*
				{
					OptionScene* pScene = NewGO<OptionScene>(0, "optionScene");
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};

			/* InGame / Debug はクラス作成後に登録する。*/
			mapSceneFactory_[MakeSceneKey(EnSceneID::InGame, EnDebugSceneID::None)] = [](GameFlow* pGameFlow) -> IScene*
				{
					InGameScene* pScene = NewGO<InGameScene>(0, "inGameScene");
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};

			/* リザルトシーン(勝敗表示→タイトル)。*/
			mapSceneFactory_[MakeSceneKey(EnSceneID::Result, EnDebugSceneID::None)] = [](GameFlow* pGameFlow) -> IScene*
				{
					ResultScene* pScene = NewGO<ResultScene>(0, "resultScene");
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};

			/* ウイニングライブ(リザルトから進む)。*/
			mapSceneFactory_[MakeSceneKey(EnSceneID::WinningLive, EnDebugSceneID::None)] = [](GameFlow* pGameFlow) -> IScene*
				{
					WinningLiveScene* pScene = NewGO<WinningLiveScene>(0, "winningLiveScene");
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};

			/* Debug配下のシーン(敵単体)。*/
			mapSceneFactory_[MakeSceneKey(EnSceneID::Debug, EnDebugSceneID::EnemySolo)] = [](GameFlow* pGameFlow) -> IScene*
				{
					DebugEnemyScene* pScene = NewGO<DebugEnemyScene>(0, "debugEnemyScene");
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};

			/* Debug選択シーン。*/
			mapSceneFactory_[MakeSceneKey(EnSceneID::Debug, EnDebugSceneID::None)] = [](GameFlow* pGameFlow) -> IScene*
				{
					DebugSelectScene* pScene = NewGO<DebugSelectScene>(0, "debugSelectScene");
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};

			/* 射撃場デバッグシーン。*/
			mapSceneFactory_[MakeSceneKey(EnSceneID::Debug, EnDebugSceneID::ShootingRange)] = [](GameFlow* pGameFlow) -> IScene*
				{
					DebugShootingRangeScene* pScene = NewGO<DebugShootingRangeScene>(0, "debugShootingRangeScene");
					pScene->SetGameFlow(pGameFlow);
					return pScene;
				};
		}


		void GameFlow::ApplyReservedSceneChange()
		{
			const uint32_t uKey = MakeSceneKey(enReserveSceneID_, enReserveDebugSceneID_);

			/* 未登録キーなら予約だけクリアする。*/
			if (mapSceneFactory_.count(uKey) == 0)
			{
				enReserveSceneID_ = EnSceneID::None;
				enReserveDebugSceneID_ = EnDebugSceneID::None;
				return;
			}

			/* 現在シーンを破棄する。*/
			if (pCurrentScene_ != nullptr)
			{
				DeleteGO(pCurrentScene_);
				pCurrentScene_ = nullptr;
			}

			/* 新しいシーンを生成する。*/
			pCurrentScene_ = mapSceneFactory_[uKey](this);

			/* 予約をクリアする。*/
			enReserveSceneID_ = EnSceneID::None;
			enReserveDebugSceneID_ = EnDebugSceneID::None;
		}
	}
}