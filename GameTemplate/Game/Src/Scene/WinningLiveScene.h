#pragma once
#include <atomic>
#include <thread>
#include "Src/Scene/IScene.h"
#include "Src/Scene/Live/LiveDancerLineup.h"
#include "Src/Scene/Live/LiveLightShow.h"
#include "Src/Scene/Live/LiveCameraMotion.h"

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @file   WinningLiveScene.h
		 * @brief  ウイニングライブ。クリアしたあと、リザルトから進んで最大90人を踊らせる。
		 *         曲(または、いちばん長い踊り)を最後まで流すか Enter でタイトルへ戻る。
		 * @author Izumida Kiryu
		 * @date   2026/11/10
		 * @note   誰が・何を・どこで踊るかは Assets/data/winningLive.json で決める(入るたびに読み直す)。
		 *         踊り手の読み込み・並び・同期は LiveDancerLineup が受け持ち、こちらは曲・カメラ・文字・流れを受け持つ。
		 *         TitleStage との違い:
		 *         TitleStage は構えの静止ポーズを繰り返し、手に銃を持たせ、カメラを横へずらしてメニューと並べる。
		 *         こちらは踊りを一度だけ通しで流し、銃は持たせず、正面から全員を映す。
		 *         照明(ステージ・ビーム・踊り手に当てる光・客席)は LiveLightShow が受け持つ(liveLight.json)。
		 *         カメラは、winningLive.json に cameraMotion(カメラの VMD)があればそれで動かし、無ければ正面の固定カメラ。
		 */
		class WinningLiveScene : public IScene
		{
		public:
			/* コンストラクタとデストラクタ。*/
			WinningLiveScene() = default;
			virtual ~WinningLiveScene();


		public:
			/* ライフサイクル。*/
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;


		private:
			/**
			 * @brief 曲の読み込みを裏で始める。曲が無ければ何もしない。
			 */
			void BeginLoadMusic();

			/**
			 * @brief 読み込みを進め、全員と曲がそろったらライブを始める。
			 */
			void UpdateLoading();

			/**
			 * @brief 全員が画面に入るようにカメラを置く。
			 */
			void SetUpCamera();

			/**
			 * @brief 曲を流し始め、踊りの時計を動かす。
			 */
			void StartLive();

			/**
			 * @brief 曲の時刻に合わせて踊りを進める。
			 * @return ライブが終わったら true。
			 */
			bool UpdateLive();

			/**
			 * @brief フォロースポットで追うセンターの人の位置を照明へ渡す。
			 */
			void UpdateLeadPositions();


		private:
			/* 踊り手。*/
			nsData::WinningLiveStatus stStatus_;	//! winningLive.json の設定。
			LiveDancerLineup stLineup_;				//! 踊り手の読み込み・並び・同期。
			nsData::LiveLightStatus stLightStatus_;	//! liveLight.json の設定。
			LiveLightShow stLightShow_;				//! 照明。
			std::vector<Vector3> vecLeadPositions_;	//! フォロースポットで追う人の位置(毎フレーム使い回す)。
			LiveCameraMotion stCameraMotion_;		//! カメラのモーション(cameraMotion)。読めなければ正面の固定カメラ。
			bool bIsLiveStarted_ = false;			//! ライブを始めたか(読み込みが終わったか)。

			/* 曲。*/
			int iMusicWaveNumber_ = -1;				//! 曲を登録した波形の番号。曲が無ければ -1。
			std::thread stMusicLoadThread_;			//! 曲(wav)を読む裏のスレッド。
			std::atomic<bool> bIsMusicLoaded_ = false;	//! 曲を読み終えたか(読めなかったときも true)。
			SoundSource* pMusic_ = nullptr;			//! 流している曲。曲が無ければ nullptr。
			float fPrevMusicSecond_ = 0.0f;			//! 前のフレームの曲の時刻。終わり際に時刻が0へ戻るのを見分ける。

			/* 踊りの進み。*/
			Stopwatch stLiveClock_;					//! 曲が無いときに踊りを進める時計。
			float fLiveEndSecond_ = 0.0f;			//! 曲が無いときの終わり(いちばん遅く踊り終わる時刻)。

			/* 文字。*/
			FontRender stTitleFont_;		//! 左上の見出し。
			FontRender stGuideFont_;		//! 操作ガイド。
			FontRender stLoadingFont_;		//! 読み込み中の表示。

			/* 抜けるときに戻すカメラの値。カメラは他のシーンと共用なので。*/
			Vector3 vSavedCameraPosition_;	//! 来たときのカメラの位置。
			Vector3 vSavedCameraTarget_;	//! 来たときの注視点。
			Vector3 vSavedCameraUp_;		//! 来たときのカメラの上(カメラのモーションはひねるので戻す)。
			float fSavedViewAngle_ = 0.0f;	//! 来たときの画角(ラジアン)。
			float fSavedNear_ = 0.0f;		//! 来たときのカメラの手前の面。
			float fSavedFar_ = 0.0f;		//! 来たときのカメラの奥の面。

			float fInputGuardTimer_ = 0.0f;	//! リザルトで押した Enter で即抜けしないための受付猶予タイマー。
			bool bIsLeaving_ = false;		//! タイトルへの切り替えを予約済みか(多重予約防止)。
		};
	}
}
