#pragma once
#include <atomic>
#include <string>
#include <thread>
#include "Src/Data/WinningLiveTable.h"
#include "Src/Data/LiveLightTable.h"

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @file   LiveStageModel.h
		 * @brief  ウイニングライブのステージのモデル(PMX)を読んで置く。動かさない(VMD は付けない)。
		 * @author Izumida Kiryu
		 * @date   2026/11/19
		 * @details winningLive.json(または曲の live.json)の stage に model が書かれていれば置く。書かれていなければ何もしない。
		 *          モデルの読み込みは重いので裏のスレッドで読み、描画の初期化とテクスチャの転送はメインスレッドで少しずつ進める。
		 *          踊り手と同じく描画エンジンの PMX のパスで描く(踊り手の影や奥行きと正しく重なる)。
		 * @note   ゲームから抜き出したステージは単位が違うことが多いので、scale で踊り手の背丈に合わせる(スクスタは約 0.1)。
		 *         照明の床(liveLight.json の stage.floor)と重なってちらつくので、ステージを置く曲では床を消す。
		 */
		class LiveStageModel
		{
		public:
			/* コンストラクタとデストラクタ。*/
			LiveStageModel() = default;
			virtual ~LiveStageModel();


		public:
			/**
			 * @brief 設定にステージがあれば、裏のスレッドで読み始める。
			 * @param stStatus ウイニングライブの設定。
			 */
			void Begin(const nsData::WinningLiveStatus& stStatus);

			/**
			 * @brief 読み込みを進める。毎フレーム呼ぶ。
			 * @return まだ読んでいれば true。読み終えた(または置かない・読めなかった)ら false。
			 */
			bool UpdateLoading();

			/**
			 * @brief 曲の時刻に合わせて、材質の色を変える(liveLight.json の stageMaterials)。毎フレーム呼ぶ。
			 * @param vecTints 材質の色のきっかけ(時刻の順)。
			 * @param fSecond  曲の時刻。
			 */
			void ApplyTints(const std::vector<nsData::LiveStageTintCue>& vecTints, float fSecond);

			/**
			 * @brief 曲の時刻に合わせて、画面の材質に映像(手続きの模様)を流す(liveLight.json の stageScreens)。毎フレーム呼ぶ。
			 * @param vecScreens 映像のきっかけ(時刻の順)。
			 * @param fSecond    曲の時刻。
			 */
			void ApplyScreens(const std::vector<nsData::LiveStageScreenCue>& vecScreens, float fSecond);

			/**
			 * @brief 画面の映像のきっかけを、指定の描画の材質に流す(ステージのモデルと小物で共通)。
			 * @param stRender   流す先の描画。
			 * @param vecScreens 映像のきっかけ(時刻の順)。材質の名前が合うものだけ効く。
			 * @param fSecond    曲の時刻。
			 */
			static void ApplyScreensTo(PMXRender& stRender, const std::vector<nsData::LiveStageScreenCue>& vecScreens, float fSecond);

			/**
			 * @brief ステージにかかるもやを設定する。毎フレーム呼んでよい。
			 * @param vColor       もやの色。
			 * @param fAmount      濃さ(0 でかからない)。
			 * @param stLightStatus かかり始め・最大の距離と高さ(liveLight.json の haze)。
			 */
			void ApplyHaze(const Vector3& vColor, float fAmount, const nsData::LiveLightStatus& stLightStatus);


		private:
			nsData::WinningLiveStatus stStatus_;	//! 設定(置く位置・大きさ・隠す材質)。
			PMXModel stModel_;					//! 読んだモデル。描画が参照するので、描画より長く持つ。
			PMXRender stRender_;				//! 描画。
			std::thread stLoadThread_;			//! モデルを読む裏のスレッド。
			std::atomic<bool> bIsDiskLoaded_ = false;	//! 裏のスレッドが読み終えたか。
			bool bIsModelValid_ = false;		//! モデルを読めたか。
			bool bIsBegun_ = false;				//! 読み始めたか(ステージがあるか)。
			bool bIsInited_ = false;			//! 描画を初期化したか。
			bool bIsRegistered_ = false;		//! 描画エンジンへ登録したか。
			bool bIsDone_ = false;				//! 読み込みを終えたか。
		};
	}
}
