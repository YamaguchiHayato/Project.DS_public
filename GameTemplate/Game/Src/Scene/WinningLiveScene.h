#pragma once
#include <atomic>
#include <thread>
#include "Src/Scene/IScene.h"
#include "Src/Scene/Live/LiveDancerLineup.h"
#include "Src/Scene/Live/LiveLightShow.h"
#include "Src/Scene/Live/LiveCameraMotion.h"
#include "Src/Scene/Live/LiveStageModel.h"
#include "Src/Scene/Live/LivePropSet.h"

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @file   WinningLiveScene.h
		 * @brief  ウイニングライブ。クリアしたあと、リザルトから進んで最大90人を踊らせる。
		 *         曲と全員の踊りが終わったら終演(決めポーズ・白い全灯・締めの特効・歓声・カメラを引く・照明を落とす)をして、
		 *         暗転してタイトルへ戻る。途中で Enter を押すと、暗転してタイトルへ戻る。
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

			/**
			 * @brief 踊り手と曲の読み込みが終わったか(LiveTransition が開くのを待つのに使う)。
			 */
			inline bool IsLoadingFinished() const
			{
				return bIsLoadFinished_;
			}

			/**
			 * @brief 描画の準備まで終わった踊り手の数(ローディング表示に使う)。
			 */
			inline int GetReadyCount() const
			{
				return stLineup_.GetReadyCount();
			}

			/**
			 * @brief 踊り手の数。
			 */
			inline int GetDancerCount() const
			{
				return stLineup_.GetDancerCount();
			}


		public:
			static constexpr const char* sObjectName_ = "winningLiveScene";	//! ゲームオブジェクトの名前(GameFlow の NewGO と同じにすること)。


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
			 * @return 曲と全員の踊りが終わったら true。
			 */
			bool UpdateLive();

			/**
			 * @brief その時刻に合わせて、踊り・照明・フォロースポットを動かす(ライブ中も終演中も)。
			 * @param fSecond         曲の頭からの秒数。
			 * @param bUseCameraMotion カメラのモーションでカメラを動かすか(終演中はシーンがカメラを引くので false)。
			 */
			void ApplyLiveTime(float fSecond, bool bUseCameraMotion);

			/**
			 * @brief フォロースポットで追うセンターの人の位置を照明へ渡す。
			 */
			void UpdateLeadPositions();

			/**
			 * @brief 全員が入る正面のカメラの位置と注視点を求める。
			 * @param fBackRate     引く距離の倍率(1 でライブの正面のカメラと同じ)。
			 * @param vOutEye       カメラの位置。
			 * @param vOutTarget    注視点。
			 */
			void CalcFrontShot(float fBackRate, Vector3& vOutEye, Vector3& vOutTarget) const;

			/**
			 * @brief 終演を始める(白い全灯・締めの特効・歓声・カメラを引き始める)。
			 */
			void BeginEnding();

			/**
			 * @brief 終演を進める。照明と歓声を落とし終えたら暗転を始める。
			 */
			void UpdateEnding(float fDeltaTime);

			/**
			 * @brief 暗転を始める。曲と歓声も一緒に小さくする。
			 */
			void BeginFadeOut();

			/**
			 * @brief 見出しと操作ガイドを出し入れする。最初は隠し、どれかキーを押したら少しの間出す。毎フレーム呼ぶ。
			 * @param bIsAnyKeyTrigger どれかキーを押した瞬間か。
			 * @param fDeltaTime       フレームの秒数。
			 */
			void UpdateOverlay(bool bIsAnyKeyTrigger, float fDeltaTime);

			/**
			 * @brief 奥のぼけのピントを、映っている踊り手に合わせる(liveLight の depthOfField)。毎フレーム呼ぶ。
			 */
			void UpdateDepthOfField();

			/**
			 * @brief 幕開けの黒い幕を、曲の時刻に合わせて溶かす(winningLive の opening)。ライブ中に毎フレーム呼ぶ。
			 */
			void UpdateOpening();

			/**
			 * @brief 暗転を進め、真っ暗になったらタイトルへ切り替える。
			 */
			void UpdateFadeOut(float fDeltaTime);

			/**
			 * @brief 曲と歓声の音量に倍率を掛ける(1 で設定どおり)。
			 */
			void SetSoundRate(float fMusicRate, float fCheerRate);


		private:
			/* 踊り手。*/
			nsData::WinningLiveStatus stStatus_;	//! winningLive.json の設定。
			LiveDancerLineup stLineup_;				//! 踊り手の読み込み・並び・同期。
			nsData::LiveLightStatus stLightStatus_;	//! liveLight.json の設定。
			LiveLightShow stLightShow_;				//! 照明。
			std::vector<Vector3> vecLeadPositions_;	//! フォロースポットで追う人の位置(毎フレーム使い回す)。
			std::vector<Vector3> vecFocusPositions_;	//! 奥のぼけのピントを合わせる候補(全員の胸の位置。毎フレーム使い回す)。
			LiveCameraMotion stCameraMotion_;		//! カメラのモーション(cameraMotion)。読めなければ正面の固定カメラ。
			LiveStageModel stStageModel_;			//! ステージのモデル(stage)。書かれていなければ置かない。
			LivePropSet stProps_;					//! ステージに置く小物(props)。

			/* 曲。*/
			int iMusicWaveNumber_ = -1;				//! 曲を登録した波形の番号。曲が無ければ -1。
			std::thread stMusicLoadThread_;			//! 曲(wav)を読む裏のスレッド。
			std::atomic<bool> bIsMusicLoaded_ = false;	//! 曲を読み終えたか(読めなかったときも true)。
			SoundSource* pMusic_ = nullptr;			//! 流している曲。曲が無ければ nullptr。

			/* 踊りの進み。*/
			Stopwatch stLiveClock_;					//! 曲が無いときに踊りを進める時計。
			float fLiveEndSecond_ = 0.0f;			//! いちばん遅く踊り終わる時刻(曲の頭から)。
			float fLiveSecond_ = 0.0f;				//! 今の曲の頭からの秒数。曲が終わったあとも、終演の間はフレームの時間で進める。

			/**
			 * @enum EnPhase
			 * @brief ライブの段階。
			 */
			enum class EnPhase : uint8_t
			{
				Loading,	//! 読み込み中。
				Live,		//! 踊っている。
				Ending,		//! 終演(決めポーズ・全灯・カメラを引く・照明を落とす)。
				FadeOut,	//! 暗転中。
				Leaving,	//! タイトルへの切り替えを予約した。
			};
			EnPhase enPhase_ = EnPhase::Loading;	//! 今の段階。
			bool bIsLoadFinished_ = false;			//! 踊り手と曲の読み込みが終わったか(遷移の幕が開くのを待っている間も true)。

			/* 終演。*/
			float fEndingTimer_ = 0.0f;				//! 終演を始めてからの秒数。
			Vector3 vEndingFromEye_;				//! 引き始めのカメラの位置。
			Vector3 vEndingFromTarget_;				//! 引き始めの注視点。
			Vector3 vEndingFromUp_;					//! 引き始めのカメラの上。
			float fEndingFromViewAngle_ = 0.0f;		//! 引き始めの画角(ラジアン)。
			Vector3 vEndingToEye_;					//! 引いた先のカメラの位置。
			Vector3 vEndingToTarget_;				//! 引いた先の注視点。
			int iCheerWaveNumber_ = -1;				//! 歓声を登録した波形の番号。無ければ -1。
			SoundSource* pCheer_ = nullptr;			//! 鳴らしている歓声。
			float fCheerRate_ = 1.0f;				//! 今の歓声の音量の倍率(暗転の始まりの値を控える)。

			/* 暗転。*/
			float fFadeTimer_ = 0.0f;				//! 暗転を始めてからの秒数。
			float fFadeFromMusicRate_ = 1.0f;		//! 暗転を始めたときの曲の音量の倍率。
			float fFadeFromCheerRate_ = 1.0f;		//! 暗転を始めたときの歓声の音量の倍率。
			float fFadeFromAlpha_ = 0.0f;			//! 暗転を始めたときの幕の濃さ(幕開けの途中で抜けたとき、幕を薄くし直さない)。
			SpriteRender stFadeSprite_;				//! 画面全体を覆う黒い幕。
			float fFadeAlpha_ = 0.0f;				//! 黒い幕の濃さ(0〜1)。
			bool bIsFadeWithCameraMotion_ = false;	//! 暗転の間もカメラのモーションで動かすか(ライブの途中で抜けたとき)。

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
			float fOverlayShowTimer_ = 0.0f;	//! 見出しと操作ガイドを出しておく残りの秒数。0 で隠していく。
			float fOverlayAlpha_ = 0.0f;	//! 見出しと操作ガイドの濃さ(0〜1)。最初は隠しておく。
			bool bWasAnyKeyPress_ = false;	//! 前のフレームにどれかキーが押されていたか(押した瞬間を知るため)。
		};
	}
}
