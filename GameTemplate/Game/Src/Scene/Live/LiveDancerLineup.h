#pragma once
#include <atomic>
#include <memory>
#include <thread>
#include <vector>
#include "Src/Data/WinningLiveTable.h"

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @file   LiveDancerLineup.h
		 * @brief  ウイニングライブで踊る人たち(最大90人)を、読み込んで、並べて、曲の時刻に合わせて踊らせる。
		 * @author Izumida Kiryu
		 * @date   2026/11/12
		 * @details 読み込みの流れ(前作のライブの9人の仕組みを、人数を増やせるように直したもの):
		 *          1. 裏のスレッドで PMX と VMD をファイルから読む。同じファイルは1回だけ読み、各人へ写す。
		 *             違うファイルどうしは並列に読む。テクスチャもここで先読みしておく。
		 *          2. 毎フレーム、決めた時間の中で何人ぶんでも描画の初期化を進める(1フレーム1人に縛らない)。
		 *          3. テクスチャの転送と物理の初期化を、決めた時間の中で順番に進める。物理の初期化は重いので1フレーム1人まで。
		 *          4. 全員そろったら、最初の姿勢を一度求めてから一斉に描画エンジンへ登録する。
		 *             読み込みの途中で現れたり、出た瞬間に素体の T ポーズが見えたりしないように。
		 *          物理(髪やスカート)は前の何人かだけ動かす。後ろの人は物理を作らないので、読み込みも毎フレームの更新も軽い。
		 * @note   TitleStage / 旧 WinningLiveScene との違い: あちらは1体をその場で読み切る(読み込みでフレームが止まる)。
		 *         こちらは人数が多いので、止まらないよう何フレームにも分けて読む。
		 */
		class LiveDancerLineup
		{
		public:
			/* コンストラクタとデストラクタ。*/
			LiveDancerLineup() = default;
			virtual ~LiveDancerLineup();


		public:
			/**
			 * @brief 踊り手を決めて、裏で読み込みを始める。
			 * @param stStatus winningLive.json の設定。
			 */
			void Begin(const nsData::WinningLiveStatus& stStatus);

			/**
			 * @brief 読み込みを1フレームぶん進める。毎フレーム呼ぶ。
			 * @return まだ読み込み中なら true。全員そろって描画エンジンへ登録し終えたら false。
			 */
			bool UpdateLoading();

			/**
			 * @brief 全員そろって踊れる状態か。
			 */
			inline bool IsReady() const
			{
				return enPhase_ == EnLoadPhase::Done;
			}

			/**
			 * @brief 曲の時刻に合わせて全員の踊りを進める。
			 * @param fSecond 曲の頭からの秒数。各人の遅らせる秒数はこの中で引く。
			 */
			void SyncTime(float fSecond);

			/**
			 * @brief いちばん遅く踊り終わる人の終わりの時刻(秒)。モーションが誰にも無ければ 0。
			 */
			float GetEndSecond() const;

			/**
			 * @brief 踊り手の数。
			 */
			inline int GetDancerCount() const
			{
				return static_cast<int>(vecDancers_.size());
			}

			/**
			 * @brief 描画の準備まで終わった人数(読み込み中の表示に使う)。
			 */
			int GetReadyCount() const;

			/**
			 * @brief 全員が立つ範囲。カメラの寄り引きに使う。
			 * @param vOutMin 足もとの最小(x, 0, z)。
			 * @param vOutMax 最大(x, いちばん背の高い人の背丈, z)。
			 * @details 背丈は読み込みが終わるまで分からないので、IsReady() のあとに呼ぶこと。
			 */
			void GetStageBounds(Vector3& vOutMin, Vector3& vOutMax) const;

			/**
			 * @brief 正面(-Z 側)のカメラから全員が横に収まるのに要る、いちばん前の列からの距離。
			 * @param fCenterX       カメラの横の位置。
			 * @param fSideMargin    両端の人の外側に空ける幅。
			 * @param fHalfViewAngleX 横の画角の半分(ラジアン)。
			 * @return 距離。後ろの列ほどカメラから遠いぶん小さく映るので、人ごとの奥行きを入れて求める。
			 */
			float CalcFitDistance(float fCenterX, float fSideMargin, float fHalfViewAngleX) const;

			/**
			 * @brief 全員を、シーンの光(照明のスポットライトなど)で照らすかどうかを切り替える。
			 * @param bIsEnabled 照らすなら true。false ならテクスチャの色のまま描く(今までどおり)。
			 * @param fBoost     明るさの倍率。
			 * @details 描画の初期化が終わった人にだけ効くので、IsReady() のあとに呼ぶこと。
			 */
			void SetSceneLighting(bool bIsEnabled, float fBoost);

			/**
			 * @brief 全員の縁の光(リムライト)を設定する。毎フレーム呼んでよい。
			 * @param fStrength 強さの倍率(1 で今までどおり)。
			 * @param vColor    色。
			 * @param fPower    鋭さ(大きいほど細い。今までは 5)。
			 */
			void SetRimLook(float fStrength, const Vector3& vColor, float fPower);

			/**
			 * @brief 並びの先頭の何人か(センター)の、今の胸のあたりの位置。フォロースポットで追うのに使う。
			 * @param iMax         何人ぶん求めるか。
			 * @param vecOutPositions 位置(描画エンジンへ登録した人だけ、並びの順に)。
			 * @details 踊りで動いた位置を「センター」ボーンから求める(1フレーム遅れ)。ボーンが無ければ立つ位置と背丈から求める。
			 */
			void GetLeadPositions(int iMax, std::vector<Vector3>& vecOutPositions);


		private:
			/**
			 * @enum EnLoadPhase
			 * @brief 読み込みの段階。
			 */
			enum class EnLoadPhase : uint8_t
			{
				None,	//! まだ始めていない。
				Disk,	//! 裏のスレッドでファイルを読んでいる。
				Init,	//! 1人ずつ描画の初期化をしている。
				Pump,	//! テクスチャの転送と物理の初期化をしている。
				Done,	//! 全員そろって描画エンジンへ登録した。
			};

			/**
			 * @struct Dancer
			 * @brief 踊り手1人ぶん。PMXRender はモデルを指したまま使うので、モデルと同じ寿命で1か所に持つ。
			 */
			struct Dancer
			{
				/* 何を・どこで踊るか。*/
				std::string sModelPath_;		//! モデル(PMX)。
				std::string sMotionPath_;		//! 踊り(VMD)。
				DirectX::XMFLOAT3 vPosition_ = { 0.0f, 0.0f, 0.0f };	//! 立つ位置。
				float fTurnDegree_ = 0.0f;		//! 向き(度)。
				float fMotionDelay_ = 0.0f;		//! 踊り出しを遅らせる秒数。
				float fMotionFps_ = 30.0f;		//! 踊りの VMD の1秒あたりのフレーム数(60fps 版の MMD で作ったものは 60)。
				bool bUsePhysics_ = false;		//! 髪やスカートの物理を動かすか。
				std::vector<std::string> vecFaceMotionPaths_;	//! 踊りに重ねる表情(VMD)。目と口が別なら複数。空なら重ねない。
				float fFaceMotionFrame_ = 0.0f;	//! 表情を重ね始めるフレーム(踊りの VMD のフレーム数)。
				bool bIsIkEnabled_ = true;		//! IK を解くか。
				bool bUseArmRestCorrection_ = false;	//! 腕の基準姿勢を補正するか。
				float fMotionArmAngle_ = 0.0f;	//! 踊りが前提にしている腕の角度(度)。
				float fMotionLegLength_ = 0.0f;	//! 踊りを作ったモデルの脚の長さ。0 なら上下の動きを縮めない。

				/* 読み込んだもの(裏のスレッドで写す)。*/
				PMXModel stModel_;				//! モデル。同じファイルの人どうしでも1人1つ持つ(描画が姿勢を書き込むため共有できない)。
				VMDLoader stMotion_;			//! 踊り。同じく1人1つ。
				bool bHasModel_ = false;		//! モデルを読めたか。読めなければこの人は出さない。
				bool bHasMotion_ = false;		//! 踊りを読めたか。読めなければ立ち姿のまま。
				float fModelHeight_ = 0.0f;		//! 頂点から測った背丈。

				/* 描画。*/
				PMXRender stRender_;			//! 描画。
				float fMotionEndSecond_ = 0.0f;	//! 踊りの終わり(秒)。
				bool bIsInited_ = false;		//! 描画の初期化を終えたか。
				bool bIsRegistered_ = false;	//! 描画エンジンに登録したか。
				int iCenterBone_ = -2;			//! 「センター」ボーンの番号(-2: まだ探していない, -1: 無い)。
			};

			/**
			 * @brief 人数ぶんの踊り手を作り、モデル・踊り・位置・物理の有無を決める。
			 */
			void BuildDancers(const nsData::WinningLiveStatus& stStatus);

			/**
			 * @brief 裏のスレッドで、ファイルを読んで各人へ写す。
			 */
			void LoadFilesInBackground();

			/**
			 * @brief 決めた時間の中で、何人ぶんでも描画の初期化を進める。
			 * @return まだ残っていれば true。
			 */
			bool InitDancers(float fBudgetMs);

			/**
			 * @brief 決めた時間の中で、テクスチャの転送と物理の初期化を進める。物理の初期化は1フレーム1人まで。
			 * @return まだ残っていれば true。
			 */
			bool PumpLoaders(float fBudgetMs);

			/**
			 * @brief 全員の最初の姿勢を求めてから、一斉に描画エンジンへ登録する。
			 */
			void ShowAll();


		private:
			std::vector<std::unique_ptr<Dancer>> vecDancers_;	//! 踊り手。PMXRender がモデルを指すので、動かないよう1人ずつ確保する。
			std::string sDefaultModelPath_;				//! 読めなかった人の代わりのモデル。
			std::string sDefaultMotionPath_;			//! 読めなかった人の代わりの踊り。
			float fDefaultMotionFps_ = 30.0f;			//! 代わりの踊りの1秒あたりのフレーム数。

			std::thread stLoadThread_;					//! ファイルを読む裏のスレッド。
			std::atomic<bool> bIsDiskLoaded_ = false;	//! 裏のスレッドが読み終えたか。
			std::atomic<bool> bIsCancel_ = false;		//! 読み込みを途中でやめるか(シーンを抜けたとき)。
			EnLoadPhase enPhase_ = EnLoadPhase::None;	//! 今の読み込みの段階。
			int iInitIndex_ = 0;						//! 次に描画の初期化をする人。
		};
	}
}
