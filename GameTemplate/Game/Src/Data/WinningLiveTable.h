#pragma once
#include <string>
#include <vector>

namespace nsApp
{
	namespace nsData
	{
		/**
		 * @struct LiveDancerStatus
		 * @brief  ウイニングライブで踊る1人ぶんの設定(winningLive.json の dancers の1要素)。
		 *         書かれていない項目は、全員共通の既定値(defaultModel など)や自動の並びで埋める。
		 */
		struct LiveDancerStatus
		{
			std::string sModelPath_;		//! モデル(PMX)。空なら defaultModel。
			std::string sMotionPath_;		//! 踊りのモーション(VMD)。空なら defaultMotion。
			float afPosition_[3] = { 0.0f, 0.0f, 0.0f };	//! 立つ位置(MMDの単位)。bHasPosition_ が false なら自動の並びで決める。
			bool bHasPosition_ = false;		//! 位置が書かれていたか。
			float fTurnDegree_ = 0.0f;		//! 向き(度)。0 でカメラの方を向く。
			float fMotionDelay_ = 0.0f;		//! 踊り出しを遅らせる秒数。列ごとにずらして波のように見せるときに使う。
			float fMotionFps_ = 0.0f;		//! 踊りの VMD が1秒何フレームで作られているか。0 なら defaultMotionFps。
			std::vector<std::string> vecFaceMotionPaths_;	//! 踊りに重ねる表情のモーション(VMD)。目と口が別ファイルのときは複数。空なら重ねない。モーフ名がモデルと合うものだけ動く。
			float fFaceMotionFrame_ = 0.0f;	//! 表情を何フレーム目から重ねるか(踊りの VMD のフレーム数で数える)。配布元に「1100フレーム目に読み込む」とあるときに使う。
			bool bIsIkEnabled_ = true;		//! 足などの IK を解くか。「IK OFF」で作られた踊りは false にする。
			bool bHasIk_ = false;			//! ik が書かれていたか。書かれていなければ defaultIk。
			float fMotionArmAngle_ = 0.0f;	//! 踊りが前提にしている腕の角度(度)。bHasMotionArmAngle_ が false なら defaultMotionArmAngle。
			bool bHasMotionArmAngle_ = false;	//! motionArmAngle が書かれていたか。
			float fMotionLegLength_ = 0.0f;	//! 踊りを作ったモデルの脚の長さ。bHasMotionLegLength_ が false なら defaultMotionLegLength。
			bool bHasMotionLegLength_ = false;	//! motionLegLength が書かれていたか。
		};

		/**
		 * @struct LivePropStatus
		 * @brief  ステージに置く小物1つ(winningLive.json の props の1要素)。おばけ・かぼちゃなど、MV の飾り用。
		 *         決めた時間だけ出し(出入りは大きさで膨らませる・しぼませる)、ふわふわ上下させたり回したりできる。光は受けない(ステージと同じ)。
		 */
		struct LivePropStatus
		{
			std::string sModelPath_;		//! モデル(PMX)。
			float afPosition_[3] = { 0.0f, 0.0f, 0.0f };	//! 置く位置(MMD の単位)。
			float fScale_ = 1.0f;			//! 大きさの倍率。
			float fTurnDegree_ = 0.0f;		//! 向き(度)。0 で正面(カメラの方)を向く。
			float fStartSecond_ = 0.0f;		//! 出す時刻(曲の秒)。
			float fEndSecond_ = 0.0f;		//! 消す時刻(曲の秒)。0 なら最後まで出す。
			float fFadeSecond_ = 0.5f;		//! 出る時に膨らませる・消える時にしぼませる秒数。
			float fBobHeight_ = 0.0f;		//! ふわふわ上下する幅(0 で動かない)。
			float fBobSpeed_ = 0.5f;		//! 上下する速さ(1秒に何往復)。
			float fSwayDegree_ = 0.0f;		//! 左右に首を振る角度(度。上下と一緒に揺れる)。
			float fBrightness_ = 1.0f;		//! 明るさの倍率。
			std::vector<std::string> vecGlowMaterials_;	//! 光らせる材質の名前(かぼちゃの顔など)。
			float fGlow_ = 2.0f;			//! 光らせる材質の明るさの倍率(1 を超えるとブルームでにじむ)。
			bool bIsHideNear_ = true;		//! 画面に大きく映りすぎたら隠すか。大きな画面など、大きく映ってよい小物は false。
		};

		/**
		 * @struct LiveCameraShift
		 * @brief  カメラのモーションの、ある時間だけカメラをずらす(winningLive.json の cameraShifts の1要素)。
		 *         別のゲームのステージ用に作られたカメラが、置いたステージのモデルの床や壁の中に入るときに使う。
		 */
		struct LiveCameraShift
		{
			float fStartSecond_ = 0.0f;		//! ずらし始める踊りの時刻(秒)。カットの頭に合わせると、途中で絵が飛ばない。
			float fEndSecond_ = 0.0f;		//! ずらし終える踊りの時刻(秒。この時刻はもうずらさない)。
			float afOffset_[3] = { 0.0f, 0.0f, 0.0f };	//! ずらす量(MMD の単位)。カメラの位置と注視点を同じだけ動かす。
		};

		/**
		 * @struct WinningLiveStatus
		 * @brief  ウイニングライブ全体の設定(Assets/data/winningLive.json)。
		 */
		struct WinningLiveStatus
		{
			/* 人数。*/
			int iDancerCount_ = 1;			//! 踊らせる人数。iMaxDancerCount_ で頭打ちにする。重いPCでは減らす。
			int iPhysicsCount_ = 9;			//! 髪やスカートの物理を動かす人数(前から数える)。後ろの人は止めて軽くする。

			/*
			 * 曲のフォルダ(例 "Assets/local/Snow Halation")。空でなければ、その中の live.json(踊り手・曲・カメラ)と
			 * light.json(照明)を、共有の設定のあと・自分用の設定(local)の前に重ねる。曲を変えるときはここだけ書き換える。
			 * 曲のフォルダの設定に書くパスは、"Assets/" で始まらなければそのフォルダからの相対パスとして読む。
			 */
			std::string sSongFolder_;

			/* 全員共通の既定値。*/
			std::string sDefaultModelPath_ = "Assets/modelData/title/player.pmx";		//! dancers にモデルが書かれていない人のモデル。
			std::string sDefaultMotionPath_ = "Assets/modelData/title/Rabbit_Hole.vmd";	//! dancers にモーションが書かれていない人の踊り。
			/*
			 * 踊りの VMD が1秒何フレームで作られているか。ふつうの MMD は 30。
			 * 60fps 版の MMD(改造版)で作られた VMD はフレーム番号が倍なので 60 にする(30 のままだと半分の速さになる)。
			 */
			float fDefaultMotionFps_ = 30.0f;
			bool bIsDefaultIkEnabled_ = true;	//! dancers に ik が書かれていない人の IK。
			/*
			 * 踊りが前提にしている腕の角度(水平から下へ何度)。T ポーズ用の踊りなら 0。
			 * 書かれていれば、モデルの腕をこの角度に合わせて補正する(A ポーズのモデルの腕が体にめり込むのを防ぐ)。
			 * 書かれていなければ補正しない(モデルの基準姿勢のまま)。
			 */
			float fDefaultMotionArmAngle_ = 0.0f;
			bool bHasDefaultMotionArmAngle_ = false;
			/*
			 * 踊りを作ったモデルの脚の長さ(左足→左足首の高さの差)。書かれていれば、モデルの脚の長さとの比で
			 * センター・グルーブの上下の動きを縮める(脚が短いモデルで、しゃがむ・膝をつくと足が床に埋まるのを防ぐ)。
			 */
			float fDefaultMotionLegLength_ = 0.0f;
			bool bHasDefaultMotionLegLength_ = false;

			/* カメラのモーション(VMD)。空か読めなければ、全員が入る正面の固定カメラ。曲の時刻で動かす。*/
			std::string sCameraMotionPath_;
			float fCameraMotionFps_ = 0.0f;		//! カメラの VMD の1秒あたりのフレーム数。0 なら defaultMotionFps。
			std::vector<LiveCameraShift> vecCameraShifts_;	//! ある時間だけカメラをずらす(ステージのモデルの中に入るカットを逃がす)。

			/*
			 * ステージのモデル(PMX)。空なら置かない(照明の床と背景だけ)。
			 * ゲームから抜き出したステージは単位が違う(スクスタは約10倍)ので、scale で踊り手の背丈に合わせる。
			 */
			std::string sStageModelPath_;
			float afStagePosition_[3] = { 0.0f, 0.0f, 0.0f };	//! 置く位置(MMD の単位)。
			float fStageScale_ = 1.0f;		//! 大きさの倍率。
			float fStageTurnDegree_ = 0.0f;	//! 向き(度)。
			float fStageBrightness_ = 1.0f;	//! 明るさの倍率(テクスチャの色に掛ける)。
			std::vector<std::string> vecStageHiddenMaterials_;	//! 描かない材質の名前(テクスチャが無くて白い板になるものなど)。
			std::vector<LivePropStatus> vecProps_;	//! ステージに置く小物(おばけ・かぼちゃなど)。

			/* 自動の並び。位置が書かれていない人は、前から1人・3人・5人…と後ろへ広がる列に並べる。*/
			int iRowGrowth_ = 2;			//! 1列下がるごとに増やす人数。
			float fSpacingX_ = 10.0f;		//! 横の間隔(MMDの単位。背丈がおよそ20)。
			float fSpacingZ_ = 10.0f;		//! 列の前後の間隔。
			float fRowDelay_ = 0.0f;		//! 1列下がるごとに踊り出しを遅らせる秒数(自動の並びの人だけ。0 で全員そろう)。

			/* 曲。*/
			std::string sMusicPath_;		//! 曲(wav)。空なら曲は流さず、いちばん長い踊りが終わるまで流す。
			float fMusicVolume_ = 1.0f;		//! 曲の音量(BGM の音量設定にさらに掛ける)。
			float fMusicOffset_ = 0.0f;		//! 曲の再生位置から踊りの時刻を引く秒数(曲の頭に無音があるときに合わせる)。
			float fStartSecond_ = 0.0f;		//! ライブを始める曲の時刻(秒)。曲の頭の無音や前置きを飛ばす(踊り・カメラ・照明もその時刻から)。

			/*
			 * 終演。曲と全員の踊りが終わったら、決めポーズのまま
			 *   白い全灯＋締めの特効＋歓声 → カメラを会場全体まで引く(fEndingWhiteSecond_)
			 *   → 照明と歓声を落とす(fEndingDimSecond_) → 暗転(fEndingFadeSecond_) → タイトルへ。
			 */
			bool bIsEndingEnabled_ = true;		//! 終演の演出をするか。false なら暗転だけしてタイトルへ。
			float fEndingWhiteSecond_ = 6.0f;	//! 白い全灯にして、カメラを引いている秒数。
			float fEndingDimSecond_ = 2.0f;		//! 照明と歓声を落とす秒数。
			float fEndingFadeSecond_ = 1.5f;	//! 暗転にかける秒数。
			float fEndingCameraBackRate_ = 1.4f;	//! 引いた先の距離(全員が入る正面のカメラの距離に対する倍率)。
			bool bIsEndingEffectEnabled_ = true;	//! 締めの特効(紙吹雪・金テープ・火花)を出すか。
			float fEndingStartSecond_ = 0.0f;	//! 終演を始める曲の時刻(秒)。0 なら曲と全員の踊りが終わってから。MV のように曲の途中で締めるときに使う。
			bool bIsEndingFinaleEnabled_ = true;	//! 白い全灯にするか。false なら照明はそれまでのきっかけのまま締める。
			bool bIsEndingCameraPullEnabled_ = true;	//! 会場全体までカメラを引くか。false ならカメラのモーションのまま締める。
			/* 幕開け。MV のように、曲の頭は黒い幕で隠しておき、決めた時刻から溶かして見せる。*/
			float fOpeningBlackSecond_ = 0.0f;	//! 黒い幕を開け始める曲の時刻(秒)。0 なら幕は使わない。
			float fOpeningFadeSecond_ = 1.0f;	//! 幕を溶かす秒数。
			std::string sCheerPath_;			//! 歓声(wav)。空なら鳴らさない。
			float fCheerVolume_ = 1.0f;			//! 歓声の音量(BGM の音量設定にさらに掛ける)。

			std::vector<LiveDancerStatus> vecDancers_;	//! 1人ずつの設定。人数より少なければ、残りは既定値と自動の並びで埋める。
		};

		/**
		 * @file   WinningLiveTable.h
		 * @brief  ウイニングライブの設定(誰が・何を・どこで踊るか)を winningLive.json から読む。
		 * @author Izumida Kiryu
		 * @date   2026/11/12
		 * @note   ほかの表と違い、シーンに入るたびに読み直す(踊り手やモーションを差し替えて、起動し直さずに確かめられるように)。
		 */
		class WinningLiveTable
		{
		public:
			/* コンストラクタとデストラクタ。*/
			WinningLiveTable() = default;
			virtual ~WinningLiveTable() = default;


		public:
			/*
			 * 人数の上限は重さではなく、描画エンジンのディスクリプタヒープの数で決まる。
			 * PMXRender は材質ごとにシェーダーから見えるヒープを1つ作り(player.pmx で1体約41個)、
			 * RTX 4060 Laptop では約4,000個で作れなくなって止まる(約98人)。余裕を見て90人にしている。
			 * Release で90人(物理9人・照明あり)は平均11.3ms・最大15.8ms で、60fps に収まる。
			 */
			static constexpr int iMaxDancerCount_ = 90;	//! 踊らせられる人数の上限。

			/**
			 * @brief JSONを読み込む。無い項目は既定値のままにする。
			 * @return 読み込んだ設定。ファイルが無ければ既定値(player.pmx が1人で踊る)。
			 */
			static WinningLiveStatus Load();
		};
	}
}
