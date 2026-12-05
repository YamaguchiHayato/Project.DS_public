#pragma once
#include <string>
#include <unordered_set>
#include "Src/Actor/Character/Common/CharacterModel.h"
#include "Src/Effect/EffectList.h"
#include "Src/Item/PickupSpawner.h"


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
			 * @file   InGameLoader.h
			 * @brief  インゲーム必須アセットの非同期読み込みと段階的構築を行うクラス。
			 * @author Yamaguchi Hayato
			 * @date   2026/11/13: 新規作成日。
			 * @date   2026/12/05: ワールド事前準備（Effect / UI / Pickup）の分割実行と重み付き進捗算出を追加。
			 */
			class InGameLoader
			{
			public:
				/**
				 * @brief  プロセス内で共有する InGameLoader の単一インスタンスを取得する。
				 * @return InGameLoader の参照。
				 */
				static InGameLoader& GetAsset();


			public:
				/* ライフサイクル。*/
				void Start();
				void Update();


			public:
				/**
				 * @brief  必須アセット読み込み・Stage/Player構築・ワールド準備がすべて完了したか。
				 * @return すべて完了済みなら true。
				 */
				bool IsEssetialDone() const;

				/**
				 * @brief  生成済みのステージクラスを取得する。
				 * @return ステージクラスのポインタ（未生成なら nullptr）。
				 */
				inline nsActor::Stage* GetStage() const
				{
					return pStage_;
				}

				/**
				 * @brief  生成済みのプレイヤークラスを取得する。
				 * @return プレイヤークラスのポインタ（未生成なら nullptr）。
				 */
				inline nsActor::Player* GetPlayer() const
				{
					return pPlayer_;
				}

				/**
				 * @brief 次のロードに備えて進行状態をリセットする。
				 */
				void ResetProgress();

				/**
				 * @brief Stage / Player のあと、InGame 開始前の準備ジョブを1件ずつ積む。
				 */
				void TryEnqueueWorldPrep();

				/**
				 * @brief  Loading 中に物資配置まで終わっているか。
				 * @return 配置済みなら true。
				 */
				inline bool IsPickupsSpawned() const
				{
					return isPickupsSpawned_;
				}

				/**
				 * @brief  すでに読み込みを開始しているかを取得する。
				 * @return Start() 済みなら true。
				 */
				inline bool IsStarted() const
				{
					return isStarted_;
				}

				/**
				 * @brief  現在のロード進捗率（0.0f〜1.0f）を返す。
				 * @return ファイル読み込みと構築の進捗率。
				 */
				float GetProgress() const;

				/**
				 * @brief  世界準備（エフェクト・UI・物資）まで終わっているか。
				 * @return 完了済みなら true。
				 */
				inline bool IsWorldPrepDone() const
				{
					return isWorldPrepDone_;
				}


			private:
				/* コンストラクタ。*/
				InGameLoader() = default;

				/**
				 * @brief モデルファイル（.tkm）の非同期読み込みとバンク登録ジョブを積む。
				 * @param path 読み込むモデルファイルのパス。
				 */
				void EnqueueModel(const char* path);

				/**
				 * @brief アニメーションファイル（.tka）の非同期読み込みとバンク登録ジョブを積む。
				 * @param path 読み込むアニメーションファイルのパス。
				 */
				void EnqueueAnimation(const std::string& path);

				/**
				 * @brief キャラのモデルとアニメーション一式を積む。
				 * @param type      読み込むモデル種別。
				 * @param modelPath 読み込むモデルのパス。
				 */
				void EnqueueCharacter(CharacterModelType type, const char* modelPath);

				/**
				 * @brief ステージの構築ステップを1件ずつメインキューへ積む。
				 */
				void TryEnqueueStageBuild();

				/**
				 * @brief プレイヤーのモデルとアニメを読み込み、BindModels を積む。
				 */
				void TryEnqueuePlayerBind();

				/**
				 * @brief ワールド事前準備（Effect / UI / Pickup）の指定ステップを実行する。
				 * @param step 実行するステップ番号（0〜2）。
				 */
				void ExecuteWorldPrepStep(int step);

				/**
				 * @brief  ファイル読み込み帯（0〜1）の進捗割合を算出する。
				 * @return 完了割合（0.0f〜1.0f）。
				 */
				float CalcFileProgress() const;


			private:
				std::unordered_set<std::string> requested_;		//!< 同じパスを2回積まないための登録済み集合。
				nsActor::Stage* pStage_ = nullptr;				//!< Loading 中に生成。呼び出し側が所有のまま使う。
				nsActor::Player* pPlayer_ = nullptr;			//!< Loading 中に生成。呼び出し側が所有のまま使う。
				int worldPrepStep_ = 0;							//!< 0=Effect 1=UI 2=Pickup 3=完了待ち。
				bool isStarted_ = false;						//!< Start() 済みか。
				bool isStageBuildEnqueued_ = false;				//!< Stage::BindStep をメインキューへ積んでいる最中か。
				bool isPlayerBindEnqueued_ = false;				//!< Player::BindModels を積んだか。

				nsEffect::EffectList prepEffects_;				//!< Loading 中の素材登録用。
				nsItem::PickupSpawner prepPickupSpawner_;		//!< Loading 中の物資配置用。
				bool isWorldPrepEnqueued_ = false;				//!< いま Main に1件積んでいるか。
				bool isPickupsSpawned_ = false;					//!< 物資配置済みか。
				bool isWorldPrepDone_ = false;					//!< 後半準備完了か。
			};
		}
	}
}