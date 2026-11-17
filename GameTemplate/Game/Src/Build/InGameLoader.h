#pragma once
#include <string>
#include <unordered_set>
#include "Src/Actor/Character/Common/CharacterModel.h"


namespace nsApp
{
	namespace nsActor
	{
		class Stage;
		class Player;
	}


	namespace nsSystem
	{
		namespace nsLoading
		{
			/**
			 * @file InGameLoader
			 * @brief アセットをロードするクラス。
			 * @autor Yamaguchi Hayato
			 * @date 2026/11/13: 新規作成日。
			 */
			class InGameLoader
			{
			public:
				/**
				 * @brief 
				 * @return 
				 */
				static InGameLoader& GetAsset();
					

			public:
				/* ライフサイクル。*/
				void Start();
				void Update();
				void Render(RenderContext& rc);


			public:
				/**
				 * @brief 必要な読み込みとStageクラスのBind()がコールし終わったか。
				 */
				bool IsEssetialDone() const;

				/**
				 * @brief ステージクラスを取得する。
				 * @return ステージクラス。
				 */
				inline nsActor::Stage* GetStage() const
				{
					return pStage_;
				};

				/**
				 * @brief 次のロードに備えて進行状態をリセットする。
				 */
				void ResetProgress();

				
				nsActor::Player& GetPlayer() const {}


			private:
				/* コンストラクタ。*/
				InGameLoader() = default;

				/**
				 * @brief 
				 * @param path 
				 */
				void EnqueueModel(const char* path);

				/**
				 * @brief 
				 * @param path
				 */
				void EnqueueAnimation(const std::string& path);

				/**
				 * @brief キャラのモデルとアニメーション一式を積む。
				 * @param type 読み込むモデル。 
				 * @param modelPath 読み込むモデルのパス。
				 */
				void EnqueueCharacter(CharacterModelType type, const char* modelPath);

				/**
				 * @brief ステージの情報を読み始める。
				 */
				void TryEnqueueStageBuild();

				/**
				 * @brief プレイヤーのモデルとアニメを読み込み、BindModels を積む。
				 */
				void TryEnqueuePlayerBind();


			private:
				std::unordered_set<std::string> requested_;	//! 同じパスを2回積まない。
				nsActor::Stage* pStage_ = nullptr; //! Loading 中に生成。呼び出し側が所有のまま使う。
				nsActor::Player* pPlayer_ = nullptr; //! Loading 中に生成。呼び出し側が所有のまま使う。
				bool isStarted_ = false; //! Start() 済みか。
				bool isStageBuildEnqueued_ = false; //! Stage::Build を積んだか。
				bool isPlayerBindEnqueued_ = false; //! Player::BindModels を積んだか。
			};
		}
	}
}