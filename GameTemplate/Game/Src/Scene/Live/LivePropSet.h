#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "Src/Data/WinningLiveTable.h"
#include "Src/Data/LiveLightTable.h"

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @file   LivePropSet.h
		 * @brief  ウイニングライブのステージに置く小物(おばけ・かぼちゃなど。winningLive.json の props)。
		 * @author Izumida Kiryu
		 * @date   2026/11/25
		 * @details 小物は小さい PMX なので、モデルはメインスレッドで読む(同じファイルは1回だけ読んで使い回す)。
		 *          描画の初期化とテクスチャの転送は、1フレームに1つずつ進める。
		 *          曲の時刻に合わせて、決めた時間だけ描画エンジンへ登録し、出入りは大きさで膨らませる・しぼませる(暗くすると黒い影になるため)。
		 *          小物が画面に大きく映りすぎるとき(カメラがすぐそばを通る・望遠で小物越しに撮る)は隠す(画面いっぱいに白い板が映らないように)。上下の揺れ・首振りもここで付ける。
		 *          光は受けない(ステージのモデルと同じ。陰はモデルのテクスチャに描いておく)。
		 */
		class LivePropSet
		{
		public:
			/* コンストラクタとデストラクタ。*/
			LivePropSet() = default;
			virtual ~LivePropSet();


		public:
			/**
			 * @brief 設定の小物のモデルを読む。小物が無ければ何もしない。
			 * @param stStatus ウイニングライブの設定。
			 */
			void Begin(const nsData::WinningLiveStatus& stStatus);

			/**
			 * @brief 描画の初期化を進める。毎フレーム呼ぶ。
			 * @return まだ用意していれば true。終えた(または小物が無い)ら false。
			 */
			bool UpdateLoading();

			/**
			 * @brief 曲の時刻に合わせて、小物を出し入れし、揺らす。毎フレーム呼ぶ。
			 * @param fSecond 曲の時刻(秒)。
			 */
			void Update(float fSecond);

			/**
			 * @brief 画面の映像のきっかけ(liveLight の stageScreens)を、小物の材質にも流す(大きな画面の小物など)。毎フレーム呼ぶ。
			 * @param vecScreens 映像のきっかけ。材質の名前が合うものだけ効く。
			 * @param fSecond    曲の時刻。
			 */
			void ApplyScreens(const std::vector<nsData::LiveStageScreenCue>& vecScreens, float fSecond);


		private:
			/**
			 * @struct Prop
			 * @brief 置いた小物1つ。
			 */
			struct Prop
			{
				nsData::LivePropStatus stStatus;	//! 設定。
				PMXModel* pModel = nullptr;			//! 読んだモデル(stModels_ が持つ)。
				PMXRender stRender;					//! 描画。
				bool bIsInited = false;				//! 描画を初期化したか。
				bool bIsReady = false;				//! テクスチャの転送まで終えたか。
				bool bIsRegistered = false;			//! 描画エンジンへ登録しているか。
				float fPhase = 0.0f;				//! 揺れの位相(小物ごとにずらす)。
				float fCenterY = 0.0f;				//! モデルの真ん中の高さ(モデルの単位)。
				float fRadius = 1.0f;				//! モデルを包む球の半径(モデルの単位)。カメラが近づいたら隠すのに使う。
			};


		private:
			std::map<std::string, std::unique_ptr<PMXModel>> stModels_;	//! 読んだモデル(ファイルごとに1つ)。描画より長く持つ。
			std::vector<std::unique_ptr<Prop>> vecProps_;	//! 置いた小物。
		};
	}
}
