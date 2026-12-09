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
	constexpr uint32_t SCENE_SHIFT = 8; //! SceneID を上位ビットへ詰めるシフト量。
}

namespace nsApp
{
	namespace nsScene
	{
		bool GameFlow::Start()
		{
			/* シーン生成関数を登録する。*/
			RegisterSceneFactory();

			/* 通常はシェーダー事前コンパイル。スモーク時はタイトル直で経路を検証する。*/
			enReserveSceneID_ = (nsDebug::IsMenuSmokeTest() || nsDebug::IsInGameSmokeTest())? EnSceneID::Title: EnSceneID::ShaderPreload;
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
			return (static_cast<uint32_t>(enSceneID) << SCENE_SHIFT) | static_cast<uint32_t>(enDebugSceneID);
		}


		void GameFlow::RegisterSceneFactory()
		{
			/* 起動時シェーダー事前コンパイル。*/
			RegisterScene<ShaderPreloadScene>(EnSceneID::ShaderPreload, EnDebugSceneID::None, "shaderPreloadScene");

			/* 起動ロゴ。*/
			RegisterScene<BootLogoScene>(EnSceneID::Logo, EnDebugSceneID::None, "bootLogoScene");

			/* タイトル（PRESS ANY KEY から）。*/
			RegisterScene<TitleScene>(EnSceneID::Title, EnDebugSceneID::None, "titleScene");

			/* メニュー（Option 戻りなど）。MenuScene を維持する。*/
			RegisterScene<MenuScene>(EnSceneID::Menu, EnDebugSceneID::None, "menuScene");

			/* ローディング。*/
			RegisterScene<LoadingScene>(EnSceneID::Loading, EnDebugSceneID::None, "loadingScene");

			/* オプション。*/
			RegisterScene<OptionScene>(EnSceneID::Option, EnDebugSceneID::None, "optionScene");

			/* 本編。*/
			RegisterScene<InGameScene>(EnSceneID::InGame, EnDebugSceneID::None, "inGameScene");

			/* リザルト。*/
			RegisterScene<ResultScene>(EnSceneID::Result, EnDebugSceneID::None, "resultScene");

			/* ウイニングライブ。*/
			RegisterScene<WinningLiveScene>(EnSceneID::WinningLive, EnDebugSceneID::None, "winningLiveScene");

			/* Debug 選択。*/
			RegisterScene<DebugSelectScene>(EnSceneID::Debug, EnDebugSceneID::None, "debugSelectScene");

			/* Debug 敵単体。*/
			RegisterScene<DebugEnemyScene>(EnSceneID::Debug, EnDebugSceneID::EnemySolo, "debugEnemyScene");

			/* Debug 射撃場。*/
			RegisterScene<DebugShootingRangeScene>(EnSceneID::Debug, EnDebugSceneID::ShootingRange, "debugShootingRangeScene");
		}


		void GameFlow::ApplyReservedSceneChange()
		{
			/* 予約されたシーン切替を反映する。*/
			const uint32_t uKey = MakeSceneKey(enReserveSceneID_, enReserveDebugSceneID_);

			/* 未登録キーなら予約だけクリアする。*/
			if (mapSceneFactory_.count(uKey) == 0)
			{
				enReserveSceneID_ = EnSceneID::None;
				enReserveDebugSceneID_ = EnDebugSceneID::None;
				return;
			}

			/* 先に次シーンを作り、そのあとで現シーンを破棄する（戻りローディングを先に出せる）。*/
			IScene* pNextScene = mapSceneFactory_[uKey](this);

			/* 現在シーンがあれば破棄する。*/
			if (pCurrentScene_ != nullptr)
			{
				DeleteGO(pCurrentScene_);
				pCurrentScene_ = nullptr;
			}

			/* 次シーンを現シーンにする。*/
			pCurrentScene_ = pNextScene;

			/* 予約をクリアする。*/
			enReserveSceneID_ = EnSceneID::None;
			enReserveDebugSceneID_ = EnDebugSceneID::None;
		}
	}
}