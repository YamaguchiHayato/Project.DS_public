#pragma once
#include <vector>
#include "Src/Data/LiveLightTable.h"

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @file   LiveLightShow.h
		 * @brief  ウイニングライブの照明。ステージ(背景・床・LED ウォール)、ムービングライトのビーム、
		 *         踊り手に当てる色の付いた光、客席のペンライトを、曲の時刻と拍に合わせて動かす。
		 * @author Izumida Kiryu
		 * @date   2026/11/12
		 * @details 何をどう照らすかは liveLight.json で決める。
		 *          灯体(rigs)は踊り手の並びに対する割合で置くので、人数や並びを変えても照明がついてくる。
		 *          きっかけ(cues)ごとに動き方・色・明るさを決め、前のきっかけから fade 秒かけて切り替える。
		 *          きっかけが書かれていなければ、拍(bpm)から8小節ごとに動き方を変える自動の演出にする。
		 * @note   ビーム・床・背景は StageLightRender、ペンライトは PenlightRender(どちらもエンジン側)が描く。
		 *         踊り手に当てる光はシーンのスポットライト(0〜3番)を使うので、抜けるときにシーンの光を元へ戻す。
		 */
		class LiveLightShow
		{
		public:
			/* コンストラクタとデストラクタ。*/
			LiveLightShow() = default;
			virtual ~LiveLightShow();


		public:
			/**
			 * @brief 照明を組み立てて、描画エンジンへ登録する。カメラを置いたあとに呼ぶこと(客席の置き場所に使う)。
			 * @param stStatus     liveLight.json の設定。
			 * @param vStageMin    踊り手が立つ範囲の最小(足もと)。
			 * @param vStageMax    踊り手が立つ範囲の最大(y はいちばん高い背丈)。
			 * @param fLiveSecond  ライブの長さ(秒)。自動の演出を組むのに使う。分からなければ 0。
			 */
			void Begin(const nsData::LiveLightStatus& stStatus, const Vector3& vStageMin, const Vector3& vStageMax, float fLiveSecond);

			/**
			 * @brief 曲の時刻に合わせて照明を動かす。毎フレーム呼ぶ。
			 * @param fSecond    曲の頭からの秒数。
			 * @param fDeltaTime 前のフレームからの秒数(ペンライトの揺れに使う)。
			 */
			void Update(float fSecond, float fDeltaTime);

			/**
			 * @brief 照明を組み立て済みか。
			 */
			inline bool IsBegun() const
			{
				return bIsBegun_;
			}


		private:
			/**
			 * @struct Fixture
			 * @brief 灯体1台。
			 */
			struct Fixture
			{
				int iRig_ = 0;					//! どのまとまりか(stStatus_.vecRigs_ の番号)。
				int iIndex_ = 0;				//! まとまりの中での番号。
				int iCount_ = 1;				//! まとまりの灯体の数。
				Vector3 vOrigin_;				//! 位置。
				Vector3 vBaseDirection_;		//! 決めた向き(照らす所へ向かう向き)。
			};

			/**
			 * @struct FixtureLook
			 * @brief 灯体1台の、ある時刻での向き・色・明るさ。
			 */
			struct FixtureLook
			{
				Vector3 vDirection_;			//! 向き。
				Vector3 vColor_;				//! 色。
				float fIntensity_ = 0.0f;		//! 明るさ。
			};

			/**
			 * @brief 床・背景・LED ウォールの範囲と色を決める。
			 */
			void BuildStage();

			/**
			 * @brief 灯体を並べる。
			 */
			void BuildFixtures();

			/**
			 * @brief 客席のペンライトを並べて、描画エンジンへ登録する。
			 */
			void BuildAudience();

			/**
			 * @brief きっかけが無いときに、拍から8小節ごとの自動の演出を組む。
			 */
			void BuildAutoCues(float fLiveSecond);

			/**
			 * @brief 灯体のまとまりに効く、今のきっかけと1つ前のきっかけを探す。
			 * @param iRig      まとまりの番号。
			 * @param fSecond   時刻。
			 * @param pOutPrev  1つ前のきっかけ(無ければ nullptr)。
			 * @return 今のきっかけ(まだ始まっていなければ nullptr)。
			 */
			const nsData::LiveLightCue* FindCue(int iRig, float fSecond, const nsData::LiveLightCue*& pOutPrev) const;

			/**
			 * @brief 1つのきっかけで、灯体1台がどこを向き、何色で、どれだけ明るいかを求める。
			 */
			FixtureLook EvaluateCue(const Fixture& stFixture, const nsData::LiveLightCue& stCue, float fBeat) const;

			/**
			 * @brief 踊り手に当てる光(シーンのスポットライト)と、LED ウォールの色を今のきっかけに合わせる。
			 */
			void UpdateKeyLights(const nsData::LiveLightCue* pCue, float fBeat);

			/**
			 * @brief 踊り手の並びに対する割合(x: 横幅の半分を1, y: 高さ, z: 前の列0・後ろの列1)をワールドの位置にする。
			 */
			Vector3 ToWorld(const float afRelative[3]) const;


		private:
			nsData::LiveLightStatus stStatus_;			//! 設定。
			StageLightRender stStageRender_;			//! ステージとビームの描画。
			PenlightRender stPenlightRender_;			//! 客席のペンライトの描画。
			bool bIsStageRegistered_ = false;			//! ステージを描画エンジンへ登録したか。
			bool bIsPenlightRegistered_ = false;		//! ペンライトを描画エンジンへ登録したか。
			bool bIsBegun_ = false;						//! 組み立てたか。

			std::vector<Fixture> vecFixtures_;			//! 灯体。
			std::vector<StageLightRender::Beam> vecBeams_;	//! このフレームのビーム(灯体と同じ並び)。

			/* 踊り手の並び。*/
			float fCenterX_ = 0.0f;						//! 横の中心。
			float fHalfWidth_ = 20.0f;					//! 横幅の半分。
			float fFrontZ_ = 0.0f;						//! 前の列の奥行き。
			float fDepth_ = 20.0f;						//! 前の列から後ろの列までの奥行き。
			float fStageHeight_ = 20.0f;				//! いちばん高い背丈。

			/* 抜けるときに戻すシーンの光。*/
			SceneLight stSavedLight_;					//! 来たときのシーンの光。
			bool bIsLightSaved_ = false;				//! 控えたか。
		};
	}
}
