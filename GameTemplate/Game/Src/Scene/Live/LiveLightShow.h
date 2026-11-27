#pragma once
#include <algorithm>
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
		 * @note   ビーム・レーザー・床・背景・特効は StageLightRender、ペンライトは PenlightRender(どちらもエンジン側)が描く。
		 *         踊り手に当てる光はシーンの光を使うので、抜けるときにシーンの光を元へ戻す。
		 *           スポットライト 0〜3番: 正面の白と、左右・後ろから今の色
		 *           スポットライト 4〜6番: センターの人を追うフォロースポット
		 *           スポットライト 7〜8番: 動くビーム2本に合わせて動く(ビームが当たった所が色づく)
		 *           スポットライト 9番:    懐中電灯の番号なので、ライブ中は消す
		 *           点光源 0〜9番:         床の前の縁から当てる足元の光(火花が出ている間は橙に揺らぐ)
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
			 * @brief フォロースポットで追う人の位置(胸のあたり)を渡す。毎フレーム、Update の前に呼ぶ。
			 * @param vecPositions 追う人の位置。先頭から iFollowSpotCount_ 人ぶんを使う。
			 */
			inline void SetLeadPositions(const std::vector<Vector3>& vecPositions)
			{
				vecLeadPositions_ = vecPositions;
			}

			/**
			 * @brief 終演を始める。その時刻から全部の灯体を白い全灯で止め、締めの特効を出す。
			 * @param fSecond          始める時刻(Update に渡している時刻と同じ時計)。
			 * @param bIsEffectEnabled 締めの特効(紙吹雪・金テープ・火花)を出すか。liveLight.json の effects.enabled が false なら出さない。
			 */
			void BeginFinale(float fSecond, bool bIsEffectEnabled);

			/**
			 * @brief 照明全体の明るさの倍率(0〜1)。終演で照明を落とすのに使う。
			 * @details ビーム・踊り手に当てる色の光・正面の白・LED ウォール・足元の光に掛ける。
			 *          センターのフォロースポットと客席のペンライトには掛けない(最後まで残す)。
			 */
			inline void SetDim(float fDim)
			{
				fDim_ = (std::max)(0.0f, (std::min)(1.0f, fDim));
			}

			/**
			 * @brief 照明を組み立て済みか。
			 */
			inline bool IsBegun() const
			{
				return bIsBegun_;
			}

			/**
			 * @struct AirLook
			 * @brief  踊り手の縁の光と、ステージにかかるもやの今の値(きっかけの値へ fade の秒数で近づけたもの)。
			 */
			struct AirLook
			{
				Vector3 vRimColor_ = Vector3(1.0f, 1.0f, 1.0f);	//! 縁の光の色。
				float fRim_ = 1.0f;					//! 縁の光の強さの倍率。
				float fRimPower_ = 5.0f;			//! 縁の光の鋭さ(大きいほど細い)。
				Vector3 vHazeColor_ = Vector3(1.0f, 1.0f, 1.0f);	//! もやの色。
				float fHaze_ = 0.0f;				//! もやの濃さ(0 でかからない)。
			};

			/**
			 * @brief 踊り手の縁の光と、ステージにかかるもやの今の値。Update のあとに読む。
			 */
			inline const AirLook& GetAirLook() const
			{
				return stAirLook_;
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
			 * @brief 決まった時刻に客席のペンライトの色を変える(audience.switches)。
			 * @param fSecond 曲の時刻。
			 */
			void UpdateAudienceSwitches(float fSecond);

			/**
			 * @brief きっかけが無いときに、拍から8小節ごとの自動の演出を組む。特効のきっかけが無ければ、盛り上がりに合わせて特効も組む。
			 */
			void BuildAutoCues(float fLiveSecond);

			/**
			 * @brief 特効のきっかけを、発生源(床の縁に横へ並べたもの)の一覧に開く。
			 */
			void BuildEffects();

			/**
			 * @brief 今出ている特効の発生源を描画へ渡す。
			 * @return 火花が噴いている強さ(0〜1)。足元の光を橙に揺らすのに使う。
			 */
			float UpdateEffects(float fSecond);

			/**
			 * @brief センターの人を追うフォロースポットと、ビームに合わせて動くスポットを置く。
			 */
			void UpdateSpotLights(bool bIsBlackout);

			/**
			 * @brief 床の前の縁から当てる足元の光を、今の色で置く。
			 */
			void UpdateFootLights(const std::vector<float>& vecColors, float fIntensity, bool bIsBlackout, float fBeat, float fSparkGlow, float fSecond);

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
			 * @brief 踊り手に当てる光(シーンのスポットライトと点光源)と、LED ウォールの色を今のきっかけに合わせる。
			 */
			void UpdateKeyLights(const nsData::LiveLightCue* pCue, float fBeat, float fSparkGlow, float fSecond);

			/**
			 * @brief 縁の光ともやの今の値を、きっかけの値へ fade の秒数で近づける。
			 * @param pCue 今のきっかけ(1つめのまとまりに効くもの)。無ければ nullptr。
			 */
			void UpdateAirLook(const nsData::LiveLightCue* pCue);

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
			std::vector<PenlightRender::Instance> vecAudienceInstances_;	//! ペンライト1本ずつ(色を変えるたびに送り直す)。
			std::vector<DirectX::XMFLOAT4> vecAudienceBaseColors_;	//! ペンライトの最初の色。
			std::vector<float> vecAudienceColorPick_;	//! 色を変えたときに何番目の色を選ぶか(0〜1)。
			std::vector<float> vecAudienceDelay_;		//! 色を変えるのが何割遅れるか(0〜1。spread を掛ける)。
			std::vector<int> vecAudienceSwitchIndex_;	//! 今どのきっかけの色か(-1 で最初の色)。
			bool bIsBegun_ = false;						//! 組み立てたか。
			float fDim_ = 1.0f;							//! 照明全体の明るさの倍率(終演で落とす)。
			float fCurrentAmbient_ = -1.0f;				//! 今の環境光(きっかけの ambient へ fade の秒数で近づける)。
			float fLastDeltaTime_ = 0.0f;				//! このフレームの経過時間(環境光を近づけるのに使う)。
			float fFollowSpotRate_ = 1.0f;				//! フォロースポットの明るさの倍率(今のきっかけの followSpot)。
			AirLook stAirLook_;							//! 縁の光ともやの今の値。
			bool bIsAirLookReady_ = false;				//! stAirLook_ に最初の値を入れたか(最初はきっかけの値へすぐ合わせる)。

			std::vector<Fixture> vecFixtures_;			//! 灯体。
			std::vector<StageLightRender::Beam> vecBeams_;	//! このフレームのビーム(灯体と同じ並び)。
			int aiBeamSpotFixture_[2] = { -1, -1 };		//! スポットを合わせて動かす灯体の番号(vecFixtures_ の番号。無ければ -1)。

			/**
			 * @struct PlannedEmitter
			 * @brief 特効の発生源1つと、出し終わる時刻。
			 */
			struct PlannedEmitter
			{
				StageLightRender::Emitter stEmitter_;	//! 描画へ渡す発生源。
				float fEndSecond_ = 0.0f;				//! 粒が全部消える時刻。
				bool bIsSpark_ = false;					//! 火花か(足元の光を揺らす)。
			};
			std::vector<PlannedEmitter> vecEmitterPlan_;	//! 特効の発生源(始まる時刻の順)。
			std::vector<StageLightRender::Emitter> vecEmitters_;	//! このフレームに出ている発生源。
			std::vector<Vector3> vecLeadPositions_;		//! フォロースポットで追う人の位置。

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
