#pragma once
#include <string>
#include <vector>

namespace nsApp
{
	namespace nsData
	{
		class ParameterFile;

		/**
		 * @enum  EnLightPattern
		 * @brief 灯体の動き方(liveLight.json の cues の pattern)。
		 */
		enum class EnLightPattern : uint8_t
		{
			Still,		//! 決めた向き(aim)のまま止める。
			Sweep,		//! 全員そろって左右に振る。
			Fan,		//! 真ん中から外へ扇のように開いて閉じる。
			Cross,		//! 隣どうしが逆へ振れて交差する。
			Wave,		//! 端から順に遅れて振れ、波が流れる。
			Circle,		//! 1台ずつずらして円を描く。
			Strobe,		//! 決めた向きのまま、拍に合わせて短く光る。
			Chase,		//! 決めた向きのまま、拍ごとに光る灯体が隣へ移る。
			Blackout,	//! 消す。
			Num,		//! 動き方の数。
		};

		/**
		 * @struct LiveLightRig
		 * @brief  灯体のまとまり1つ(トラスの列・左右のタワーなど)。
		 *         位置は踊り手の並びに対する割合で書く。人数や並びを変えても、照明がついてくる。
		 *         x: 並びの中心から横幅の半分を1とした割合, y: 高さ(MMDの単位), z: 前の列を0・後ろの列を1とした割合。
		 */
		struct LiveLightRig
		{
			std::string sName_;				//! 名前(cues の groups で指す)。
			int iCount_ = 8;				//! 灯体の数。from から to へ等間隔に並べる。
			float afFrom_[3] = { -1.2f, 45.0f, 1.2f };	//! 1台目の位置。
			float afTo_[3] = { 1.2f, 45.0f, 1.2f };		//! 最後の灯体の位置。
			float afAim_[3] = { 0.0f, 0.0f, 0.3f };		//! 決めた向きで照らす所(同じ割合の書き方)。
			float fAimSpread_ = 0.6f;		//! 照らす所を、灯体の横の位置に合わせてどれだけ散らすか(0 で全員1点に集まる)。
			float fBeamAngle_ = 10.0f;		//! ビームの広がり(全角・度)。
			float fLength_ = 140.0f;		//! ビームの長さ。
			float fWidth_ = 0.6f;			//! ビームの根元の太さ。
			float fHeadSize_ = 3.0f;		//! 灯体の光の玉の大きさ。
			float fIntensity_ = 1.0f;		//! 明るさの倍率。
			float fSwing_ = 1.0f;			//! 動きの大きさの倍率(0 で動かない)。
			float fFanAngle_ = 0.0f;		//! 決めた向きを、1台目から最後へ左右に扇状に開く角度(全角・度)。同じ場所に並べたレーザーを広げるのに使う。
			bool bIsLaser_ = false;			//! レーザーか(細い光の線で描き、床に光の輪を落とさない)。
		};

		/**
		 * @enum  EnLiveEffect
		 * @brief 特効の種類(liveLight.json の effects の type)。
		 */
		enum class EnLiveEffect : uint8_t
		{
			Confetti,	//! 紙吹雪。打ち上げて、ひらひら落ちる。
			Tape,		//! 金テープ。細長く、ゆっくり回りながら落ちる。
			Sparks,		//! 火花。床から噴き上げる。duration の間出し続ける。
			Snow,		//! 雪。ステージと客席の上から、duration の間ゆっくり降り続ける(始まった時にはもう降っている)。
			Trees,		//! イルミネーションの並木。ステージの左右と奥に、電球を巻いた木を並べて duration の間灯す。
			XmasTree,	//! イルミネーションのクリスマスツリー。ステージの奥の真ん中に、円錐の大きな木を1本灯す。
			Glitter,	//! キラキラ。踊り手のまわりに、十字に光る粒が現れて漂いながら瞬いて消える(締めの演出など)。
			Fog,		//! 地面を這うスモーク。ステージと客席の床に、duration の間立ち込めてゆっくり流れる(始まった時にはもう立ち込めている)。
			Flame,		//! 炎の柱。床の前(または奥)の縁から、duration の間炎を噴き上げる。
			Fall,		//! 光の滝。踊り手の後ろの高い所から、尾を引く光の粒が duration の間流れ落ち続ける。
			Moon,		//! 三日月。空(position。省略で奥の右上)に、duration の間出す。
			Num,		//! 種類の数。
		};

		/**
		 * @struct LiveEffectCue
		 * @brief  特効のきっかけ1つ。
		 */
		struct LiveEffectCue
		{
			float fTime_ = 0.0f;			//! 始まる時刻(曲の頭からの秒)。
			EnLiveEffect enType_ = EnLiveEffect::Confetti;	//! 種類。
			float fDuration_ = 0.0f;		//! 火花は出し続ける秒数、紙吹雪・金テープは打ち出す時間の幅。0 なら種類ごとの既定。
			bool bIsBack_ = false;			//! 床の奥の縁から出すか(false なら前の縁)。
			int iCount_ = 0;				//! 発生源の数(横に等間隔に並べる)。0 なら種類ごとの既定。
			float fPower_ = 0.0f;			//! 打ち出す速さ。0 なら種類ごとの既定。
			float fSize_ = 0.0f;			//! 粒の大きさ。0 なら種類ごとの既定。
			std::vector<float> vecColors_;	//! 色(1つめと2つめを使う。火花は熱い色と冷めた色)。空なら種類ごとの既定。
			float fWidthRate_ = 1.0f;		//! 発生源を並べる横幅の倍率(紙吹雪・金テープ・火花・炎・光の滝)。踊り手が少なくて狭いとき、ステージの端まで広げる。
			float afPosition_[3] = { 0.0f, 0.0f, 0.0f };	//! 置く位置(MMD の単位)。三日月だけが使う。bHasPosition_ が false なら種類ごとの既定の場所。
			bool bHasPosition_ = false;		//! position が書かれていたか。
		};

		/**
		 * @struct LiveLightCue
		 * @brief  照明のきっかけ1つ。その時刻から次のきっかけまで、この動き方・色で照らす。
		 */
		struct LiveLightCue
		{
			float fTime_ = 0.0f;			//! 始まる時刻(曲の頭からの秒)。
			EnLightPattern enPattern_ = EnLightPattern::Still;	//! 動き方。
			std::vector<float> vecColors_;	//! 色の並び(r, g, b を3つずつ)。灯体に順に割り当てる。
			float fSpeed_ = 1.0f;			//! 動きの速さ(1 で1小節に1往復)。
			float fIntensity_ = 1.0f;		//! 明るさ。
			float fFade_ = 1.0f;			//! 前のきっかけから切り替わるのにかける秒数。
			bool bBeatFlash_ = false;		//! 拍ごとにパッと明るくするか。
			bool bColorChase_ = false;		//! 拍ごとに色を隣の灯体へ送るか。
			std::vector<std::string> vecGroups_;	//! 効かせる灯体のまとまり。空なら全部。
			float fFollowSpot_ = -1.0f;		//! このきっかけの間のフォロースポットの明るさの倍率(1つめのまとまりに効くきっかけだけ見る)。負なら 1。0 で消す。
			float fAmbient_ = -1.0f;		//! このきっかけの間の環境光(1つめのまとまりに効くきっかけだけ見る)。負なら keyLight.ambient のまま。0 近くで、前から照らさずシルエットにする。
			float fRim_ = -1.0f;			//! 踊り手の縁の光の強さの倍率(1つめのまとまりに効くきっかけだけ見る)。負なら 1。逆光のシルエットで上げる。
			float fRimPower_ = -1.0f;		//! 縁の光の鋭さ(大きいほど細い)。負なら 5。太く光らせるときは 2 くらいまで下げる。
			std::vector<float> vecRimColor_;	//! 縁の光の色(r, g, b)。空なら白。
			float fHaze_ = -1.0f;			//! ステージにかかるもやの濃さ(0〜1。1つめのまとまりに効くきっかけだけ見る)。負なら haze.amount のまま。
			std::vector<float> vecHazeColor_;	//! もやの色(r, g, b)。空なら haze.color のまま。
		};

		/**
		 * @struct LiveAudienceSwitch
		 * @brief  客席のペンライトの色を、曲の途中で一斉に変える(liveLight.json の audience.switches の1要素)。
		 *         Snow halation のサビで白からオレンジに変えるような、客席の決まりごと用。
		 */
		struct LiveAudienceSwitch
		{
			float fTime_ = 0.0f;			//! 変える時刻(秒)。
			std::vector<float> vecColors_;	//! 変えたあとの色の並び(r, g, b を3つずつ)。1本ずつこの中から選ぶ。
			float fSpread_ = 0.3f;			//! 全員が変え終わるまでの秒数(人によって少しずつ遅れる)。0 で全員同時。
			float fIntensity_ = 1.0f;		//! 変えたあとの明るさの倍率(折るライトは明るいので 1 より大きくする)。
		};

		/**
		 * @struct LiveStageTintCue
		 * @brief  ステージのモデルの材質の色を、曲の途中で変える(liveLight.json の stageMaterials の1要素)。
		 *         ステージに描かれたイルミネーションを、点けたり消したり、白からオレンジに変えたりするのに使う。
		 */
		struct LiveStageTintCue
		{
			float fTime_ = 0.0f;			//! 変える時刻(秒)。
			std::vector<std::string> vecMaterials_;	//! 効かせる材質の名前。
			float afColor_[3] = { 1.0f, 1.0f, 1.0f };	//! テクスチャの色に掛ける色(白で元の色のまま)。
			float fIntensity_ = 1.0f;		//! 明るさの倍率(色にさらに掛ける)。
			float fFade_ = 0.3f;			//! 前の色から変わるのにかける秒数。
			bool bIsLuminance_ = false;		//! テクスチャを明るさだけ(白黒)にしてから色を掛けるか。テクスチャの色と遠い色(オレンジの電球をピンクに)にするとき使う。このきっかけの時刻で切り替わる。
		};

		/**
		 * @struct LiveStageScreenCue
		 * @brief  ステージのモデルの画面の材質に、手続きで描く映像(模様)を流す(liveLight.json の stageScreens の1要素)。
		 *         テクスチャの明るさ(LED の粒)に模様の色を掛ける。この時刻で切り替わる(混ぜない)。
		 */
		struct LiveStageScreenCue
		{
			float fTime_ = 0.0f;			//! 切り替える時刻(秒)。
			std::vector<std::string> vecMaterials_;	//! 効かせる材質の名前。
			float fPattern_ = 0.0f;			//! 模様(PMXRender::SCREEN_*。0 で映像を止めてテクスチャのまま)。
			std::vector<float> vecColors_;	//! 色(r, g, b を3つずつ。最大4色)。
			float fSpeed_ = 1.0f;			//! 速さ。
			float fScale_ = 10.0f;			//! 模様の大きさ(ワールドの単位)。
			float afCenter_[3] = { 0.0f, 20.0f, 0.0f };	//! 模様の中心(ワールド)。
			float afUvCenter_[2] = { 0.5f, 0.5f };		//! 板1枚の真ん中の UV(板ごとの色で使う)。
		};

		/**
		 * @struct LiveLightStatus
		 * @brief  ライブの照明全体の設定(Assets/data/liveLight.json)。
		 */
		struct LiveLightStatus
		{
			/* 拍。*/
			float fBpm_ = 128.0f;			//! 曲の速さ(1分あたりの拍の数)。
			float fBeatOffset_ = 0.0f;		//! 最初の拍の時刻(秒)。

			/* ステージ。色は r, g, b(, 明るさ)。*/
			float afBackdropTop_[3] = { 0.02f, 0.02f, 0.07f };		//! 背景の上の色。
			float afBackdropBottom_[3] = { 0.0f, 0.0f, 0.0f };		//! 背景の下の色。
			float afFloorColor_[3] = { 0.025f, 0.025f, 0.035f };	//! 床の色。
			float afEdgeColor_[4] = { 0.4f, 0.6f, 1.0f, 1.5f };		//! 床の前の縁の光の色と明るさ。
			float fFloorMargin_ = 18.0f;	//! 踊り手の並びの横と後ろに広げる床の幅。
			float fFrontMargin_ = 8.0f;		//! 前の列から床の前の縁までの距離。
			float fHaze_ = 0.6f;			//! ビームのもやの揺らぎ(0〜1)。
			float fPoolIntensity_ = 0.8f;	//! 床に落ちる光の輪の明るさ。
			bool bIsFloorEnabled_ = true;	//! 床(と前の縁の光)を描くか。ステージのモデルを置くときは false にする(床が重なってちらつく)。
			bool bIsWallEnabled_ = true;	//! 奥の LED ウォールを出すか。
			float fWallHeight_ = 40.0f;		//! LED ウォールの高さ。
			float fWallIntensity_ = 0.3f;	//! LED ウォールの明るさ。
			float fWallSpeed_ = 1.0f;		//! LED ウォールの模様の流れる速さ。
			float fWallCellSize_ = 1.2f;	//! LED ウォールの粒の間隔。

			/* 踊り手に当てる光(シーンのスポットライト)。*/
			bool bIsKeyLightEnabled_ = true;	//! 踊り手に色の付いた光を当てるか。
			float fKeyIntensity_ = 1.0f;	//! 当てる光の明るさ。
			float fAmbient_ = 0.12f;		//! ライブ中の環境光(暗いほど照明の色が目立つ)。
			bool bIsBeamSpotEnabled_ = true;	//! 動くビームのうち2本に合わせて、踊り手を照らすスポットも動かすか(ビームが当たった所が色づく)。
			float fBeamSpotIntensity_ = 1.2f;	//! そのスポットの明るさ。

			/* ステージのモデルにかかるもや(winningLive の stage を置いたときだけ効く)。濃さと色は、きっかけの haze / hazeColor で変えられる。*/
			float fHazeAmount_ = 0.0f;		//! 既定の濃さ(0〜1)。0 でかからない。
			float afHazeColor_[3] = { 1.0f, 0.85f, 0.55f };	//! 既定の色。
			float fHazeStart_ = 100.0f;		//! かかり始めるカメラからの距離。
			float fHazeEnd_ = 1500.0f;		//! 濃さが最大になる距離。
			float fHazeBottom_ = 0.0f;		//! かかり始める高さ。
			float fHazeTop_ = 0.0f;			//! 濃さが最大になる高さ。bottom 以下なら高さで変えない。

			/* 被写界深度(奥のぼけ)。ピントはカメラに映っている踊り手のうち、いちばん手前の人に合わせる。*/
			bool bIsDofEnabled_ = false;	//! 奥をぼかすか。
			float fDofStartRate_ = 0.3f;	//! ピントからぼけ始めるまでの奥行き(ピントの距離に対する割合)。
			float fDofFullRate_ = 1.5f;		//! ぼけ始めてから最大になるまでの奥行き(同上)。
			float fDofStrength_ = 1.0f;		//! 最大のぼけの濃さ(0〜1)。

			/* センターの人を追うフォロースポット(シーンのスポットライト)。*/
			int iFollowSpotCount_ = 3;		//! 追う人数(踊り手の並びの先頭から)。0 で使わない。最大3。
			float fFollowSpotIntensity_ = 1.1f;	//! 明るさ。
			float afFollowSpotColor_[3] = { 1.0f, 0.95f, 0.86f };	//! 色。

			/* 床の前の縁から当てる足元の光(シーンの点光源)。*/
			bool bIsFootLightEnabled_ = true;	//! 当てるか。
			float fFootLightIntensity_ = 0.9f;	//! 明るさ。

			/* 客席のペンライト。*/
			int iAudienceCount_ = 300;		//! ペンライトの本数。0 で出さない。
			float fAudienceY_ = -3.0f;		//! 客席の高さ(ステージより少し低くする。ペンライトの先が床の高さを少し越える)。
			float afAudienceArea_[4] = { 0.0f, 0.0f, 0.0f, 0.0f };	//! 客席の範囲 x0, z0, x1, z1(ワールド)。bHasAudienceArea_ が false なら踊り手の並びから決める。
			bool bHasAudienceArea_ = false;	//! area が書かれていたか。
			float fAudienceIntensity_ = 1.0f;	//! ペンライトの明るさの倍率(本数が多い・カメラが客席に入るときに下げる)。
			float fAudienceRise_ = 0.0f;	//! 客席の段の上がり方(ステージから1離れるごとに高くする量。階段状の客席用)。
			std::vector<float> vecAudienceColors_;	//! ペンライトの色の並び(r, g, b を3つずつ)。
			std::vector<LiveAudienceSwitch> vecAudienceSwitches_;	//! 曲の途中でペンライトの色を変えるきっかけ(時刻の順)。

			/* ステージのモデルの材質の色(winningLive の stage を置いたときだけ効く)。*/
			std::vector<LiveStageTintCue> vecStageTints_;	//! 時刻の順。
			std::vector<LiveStageScreenCue> vecStageScreens_;	//! 画面の材質に流す映像(時刻の順)。

			/* 灯体ときっかけ。*/
			std::vector<LiveLightRig> vecRigs_;	//! 灯体のまとまり。
			std::vector<LiveLightCue> vecCues_;	//! きっかけ(時刻の順)。空なら拍から自動で組む。

			/* 特効。*/
			bool bIsEffectEnabled_ = true;	//! 特効を出すか。
			float fEffectIntensity_ = 1.0f;	//! 特効の明るさの倍率。
			bool bIsAutoEffectKept_ = false;	//! 特効のきっかけを書いても、自動の演出の特効(火花・紙吹雪・金テープ)を残すか。
			std::vector<LiveEffectCue> vecEffects_;	//! 特効のきっかけ(時刻の順)。空で cues も空なら、自動の演出の盛り上がりに合わせて出す。
		};

		/**
		 * @file   LiveLightTable.h
		 * @brief  ライブの照明の設定を liveLight.json から読む。
		 * @author Izumida Kiryu
		 * @date   2026/11/12
		 * @note   WinningLiveTable と同じく、シーンに入るたびに読み直す(照明を詰めるとき起動し直さなくてよいように)。
		 *         色は "#ff3366 #33ccff" のように、#rrggbb を空白で区切って並べる。
		 */
		class LiveLightTable
		{
		public:
			/* コンストラクタとデストラクタ。*/
			LiveLightTable() = default;
			virtual ~LiveLightTable() = default;


		public:
			/**
			 * @brief JSONを読み込む。無い項目は既定値のままにする。
			 * @param sSongFolder 曲のフォルダ(winningLive の song)。空でなければ、その中の light.json を
			 *                    liveLight.json のあと・liveLight.local.json の前に重ねる(曲ごとの照明)。
			 * @return 読み込んだ設定。灯体が書かれていなければ、既定の灯体(トラス・左右のタワー・床の前)を入れる。
			 */
			static LiveLightStatus Load(const std::string& sSongFolder = "");

			/**
			 * @brief "#rrggbb #rrggbb …" を r, g, b の並びにする。読めない語は飛ばす。
			 * @param sText 色の並び。
			 * @return r, g, b を3つずつ並べたもの。
			 */
			static std::vector<float> ParseColors(const std::string& sText);


		private:
			/**
			 * @brief 読み込んだファイルの内容で設定を上書きする。書かれていない項目は今の値のまま。
			 * @param stFile   読み込んだファイル。
			 * @param stStatus 上書きする設定。
			 * @note  liveLight.json と自分用の liveLight.local.json の両方にこれを順に掛ける。
			 *        rigs は1つ以上書かれていれば、cues と effects.cues は書かれていれば(空の配列でも)丸ごと置き換える。
			 */
			static void ApplyFile(ParameterFile& stFile, LiveLightStatus& stStatus);
		};
	}
}
