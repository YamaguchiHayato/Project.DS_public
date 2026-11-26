#include "stdafx.h"
#include "LiveLightShow.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <sstream>

namespace
{
	const float fTwoPi_ = 6.28318530f;				//! 1周(ラジアン)。
	const float fBeatsPerBar_ = 4.0f;				//! 1小節の拍の数。
	const float fMinHalfWidth_ = 14.0f;				//! 並びが狭いとき(1人など)でも、照明を置く横幅の半分の最小。
	const float fMinDepth_ = 16.0f;					//! 並びが浅いときでも、照明を置く奥行きの最小。

	/* 動き。度で持ち、動きの大きさ(swing)を掛けて使う。*/
	const float fPanDegree_ = 38.0f;				//! 左右に振る大きさ。
	const float fTiltDegree_ = 16.0f;				//! 上下に振る大きさ。

	/* 明るさ。*/
	const float fBeamBrightness_ = 0.4f;			//! ビームの明るさの基準(シェーダーで縁ほど薄くなる)。
	const float fStrobeOnRate_ = 0.12f;				//! ストロボで光っている、半拍の中の割合。
	const float fStrobeIntensity_ = 1.8f;			//! ストロボが光ったときの明るさ。
	const float fChaseLeadIntensity_ = 1.5f;		//! 追いかけで先頭の灯体の明るさ。
	const float fChaseTailIntensity_ = 0.35f;		//! 追いかけで先頭の1つ後ろの明るさ。
	const float fChaseRestIntensity_ = 0.05f;		//! 追いかけでそれ以外の明るさ。
	const float fBeatFlashBase_ = 0.55f;			//! 拍で明滅させるときの、いちばん暗いときの明るさ。
	const float fBeatFlashPeak_ = 0.75f;			//! 拍で明滅させるときに、拍の頭で足す明るさ。
	const float fBeatFlashDecay_ = 7.0f;			//! 拍の頭から暗くなる速さ。

	/* 客席。*/
	const unsigned int uAudienceSeed_ = 20261112u;	//! ペンライトの並びを毎回同じにするための種。
	const float fAudienceWidthRate_ = 1.7f;			//! 客席の横幅(並びの横幅に対する倍率)。
	const float fAudienceGap_ = 4.0f;				//! 床の前の縁から客席までの距離。
	const float fAudienceDepthRate_ = 0.5f;			//! 客席の奥行き(床の前の縁からカメラまでの距離に対する割合)。
	const float fAudienceIntensity_ = 1.6f;			//! ペンライトの明るさ。

	/* 踊り手に当てる光(シーンのスポットライトの番号と、置き方)。*/
	const int iKeyFrontSlot_ = 0;					//! 正面から顔を見せる光。
	const int iKeyLeftSlot_ = 1;					//! 左から当てる色の光。
	const int iKeyRightSlot_ = 2;					//! 右から当てる色の光。
	const int iKeyBackSlot_ = 3;					//! 後ろの上から輪郭を光らせる色の光。
	const float fKeyFrontRate_ = 0.55f;				//! 正面の光の明るさ(色の光に対する割合)。
	const float fKeyBlackoutRate_ = 0.15f;			//! 暗転中に残す正面の光の明るさ。
	const float fKeyRangeRate_ = 3.0f;				//! スポットライトの届く距離(光から並びの中心までの距離に対する倍率)。遠くの光も弱まりすぎないように。
	const float fKeyMinAngle_ = 0.7f;				//! スポットライトの広がりの最小(ラジアン)。
	const float fKeyAngleMargin_ = 1.3f;			//! 並びの端まで入るよう、広がりに足す余裕(倍率)。
	const Vector3 vKeyFrontColor_ = { 0.9f, 0.92f, 1.0f };	//! 正面の光の色。

	/* LED ウォールの色は、今の色の並びをこの割合で使う。*/
	const float fWallColorRate_ = 0.8f;				//! LED ウォールに使う色の濃さ。

	/**
	 * @brief 自動の演出の1区切りの中の、灯体のまとまり1つぶんの動き。
	 *        同じ区切りの中では後に書いたものが勝つ(groups が空の1つめで全部を動かし、続けて一部だけ上書きする)。
	 */
	struct AutoLayer
	{
		int iSegment;								//! 何番目の区切りか(aAutoSegment_ の番号)。
		const char* pGroups;						//! 効かせるまとまり(空白区切り・頭が一致すれば効く)。"" なら全部。
		nsApp::nsData::EnLightPattern enPattern;	//! 動き方。
		const char* pColors;						//! 色。
		float fSpeed;								//! 速さ。
		float fIntensity;							//! 明るさ。
		bool bBeatFlash;							//! 拍で明滅させるか。
		bool bColorChase;							//! 拍で色を送るか。
	};

	/**
	 * @brief 自動の演出の1区切りで出す特効。
	 */
	struct AutoSegment
	{
		bool bSparksFront;							//! 前の縁から火花。
		bool bSparksBack;							//! 奥の縁から火花。
		bool bConfetti;								//! 紙吹雪と金テープ。
	};

	/*
	 * 自動の演出。0番は曲の頭だけ(静かに始める)、1番から先を8小節ごとに繰り返す。
	 * 4番は火花、最後(7番)は盛り上がり(速く・明滅・色送り・レーザー全開・火花・紙吹雪)。
	 * 灯体のまとまりの名前は liveLight.json の rigs に合わせてある(truss* / side* / floor* / laser*)。
	 */
	using EnPattern = nsApp::nsData::EnLightPattern;
	const AutoLayer aAutoLayer_[] =
	{
		/* 0: 静かな頭。白と暖色で止めておき、奥の床から背中を照らす。*/
		{ 0, "",           EnPattern::Still,    "#ffffff #ffd9a0",                 1.0f, 0.6f, false, false },
		{ 0, "floorFront", EnPattern::Blackout, "#ffffff",                         1.0f, 0.0f, false, false },
		{ 0, "floorBack",  EnPattern::Still,    "#ffd9a0",                         1.0f, 0.5f, false, false },
		{ 0, "laser",      EnPattern::Blackout, "#ffffff",                         1.0f, 0.0f, false, false },

		/* 1: 青でゆっくり振る。*/
		{ 1, "",           EnPattern::Sweep,    "#4fc3ff #ffffff",                 0.5f, 1.0f, false, false },
		{ 1, "side",       EnPattern::Fan,      "#4fc3ff",                         0.5f, 0.8f, false, false },
		{ 1, "floor",      EnPattern::Wave,     "#4fc3ff #9c6bff",                 0.5f, 0.7f, false, false },
		{ 1, "laser",      EnPattern::Blackout, "#ffffff",                         1.0f, 0.0f, false, false },

		/* 2: 桃と紫の扇。拍で明滅。*/
		{ 2, "",           EnPattern::Fan,      "#ff4fa0 #9c6bff",                 0.5f, 1.0f, true,  false },
		{ 2, "floorBack",  EnPattern::Fan,      "#ff4fa0",                         1.0f, 1.0f, true,  false },
		{ 2, "laser",      EnPattern::Blackout, "#ffffff",                         1.0f, 0.0f, false, false },

		/* 3: 3色の波。真ん中のレーザーだけ出す。*/
		{ 3, "",           EnPattern::Wave,     "#4fc3ff #9c6bff #ff4fa0",         1.0f, 1.0f, false, true  },
		{ 3, "laser",      EnPattern::Blackout, "#ffffff",                         1.0f, 0.0f, false, false },
		{ 3, "laserC",     EnPattern::Fan,      "#4fffb0 #4fc3ff",                 0.5f, 1.0f, false, false },

		/* 4: 黄と桃の交差。前の床はストロボ、レーザーも交差。火花。*/
		{ 4, "",           EnPattern::Cross,    "#ffe14f #ff4fa0",                 1.0f, 1.0f, true,  false },
		{ 4, "floorFront", EnPattern::Strobe,   "#ffffff",                         1.0f, 1.0f, false, false },
		{ 4, "laser",      EnPattern::Cross,    "#ff4fa0 #ffe14f",                 1.0f, 1.0f, false, false },

		/* 5: 落ち着く所。紫と青で円、床と手前のトラスは消す。*/
		{ 5, "",           EnPattern::Circle,   "#9c6bff #4fc3ff",                 0.5f, 0.8f, false, false },
		{ 5, "trussFront", EnPattern::Blackout, "#ffffff",                         1.0f, 0.0f, false, false },
		{ 5, "floor",      EnPattern::Blackout, "#ffffff",                         1.0f, 0.0f, false, false },
		{ 5, "laser",      EnPattern::Wave,     "#9c6bff #4fc3ff",                 0.5f, 0.8f, false, false },

		/* 6: 盛り上がりの前。追いかけと、横のストロボで煽る。*/
		{ 6, "",           EnPattern::Chase,    "#ffffff #4fc3ff",                 1.0f, 1.0f, false, false },
		{ 6, "side",       EnPattern::Strobe,   "#ffffff",                         1.0f, 1.0f, false, false },
		{ 6, "laser",      EnPattern::Blackout, "#ffffff",                         1.0f, 0.0f, false, false },

		/* 7: 盛り上がり。全部速く振り、レーザー全開。火花と紙吹雪。*/
		{ 7, "",           EnPattern::Sweep,    "#ff4fa0 #ffe14f #4fc3ff",         2.0f, 1.0f, true,  true  },
		{ 7, "floorBack",  EnPattern::Fan,      "#ff4fa0 #ffe14f #4fc3ff",         2.0f, 1.0f, true,  true  },
		{ 7, "floorFront", EnPattern::Strobe,   "#ffffff",                         1.0f, 1.0f, false, false },
		{ 7, "laser",      EnPattern::Fan,      "#ff4fa0 #4fc3ff #ffe14f #4fffb0", 2.0f, 1.2f, false, true  },
	};
	const AutoSegment aAutoSegment_[] =
	{
		{ false, false, false },	// 0
		{ false, false, false },	// 1
		{ false, false, false },	// 2
		{ false, false, false },	// 3
		{ true,  false, false },	// 4
		{ false, false, false },	// 5
		{ false, false, false },	// 6
		{ true,  true,  true  },	// 7
	};
	const float fAutoCueBars_ = 8.0f;				//! 自動の演出を切り替える小節の数。
	const float fAutoCueFade_ = 1.5f;				//! 自動の演出の切り替えにかける秒数。
	const float fAutoCueMinSecond_ = 180.0f;		//! ライブの長さが分からないときに組んでおく長さ(秒)。
	const float fAutoFinaleLeadSecond_ = 15.0f;		//! ライブの終わりの何秒前に、締めの紙吹雪を打つか。
	const float fAutoFinaleMinSecond_ = 45.0f;		//! ライブがこれより短ければ締めの紙吹雪は打たない。

	/* 終演(BeginFinale)。*/
	const char* sFinaleColors_ = "#fff4e0";			//! 終演の全灯の色(少し暖かい白)。
	/*
	 * 終演の全灯の明るさ。全部の灯体が同時に白く光るので、ふだんのきっかけ(0.6〜1.0)より低くする。
	 * 1.3 だとブルームで画面全体が真っ白に飛んだ(2026-11-17 の実機確認)。
	 */
	const float fFinaleIntensity_ = 0.4f;
	const float fFinaleFade_ = 0.4f;				//! 終演の全灯へ切り替える秒数(曲の終わりに合わせて素早く)。

	/* 特効。種類ごとの既定(liveLight.json の effects で書かなかった項目)。*/
	struct EffectDefault
	{
		int iEmitterCount;		//! 発生源の数。
		float fDuration;		//! 出し続ける秒数(紙吹雪・金テープは打ち出す時間の幅)。
		float fPower;			//! 打ち出す速さ。
		float fSize;			//! 粒の大きさ。
		int iParticleCount;		//! 発生源1つあたりの粒の数。
		float fSpread;			//! 打ち出す向きのばらつき。
		float fIntensity;		//! 明るさ。
		float fTailSecond;		//! 出し終えてから粒が消えるまでの秒数(シェーダーの寿命に合わせる)。
		const char* pColors;	//! 色。
	};
	const EffectDefault aEffectDefault_[] =
	{
		/* 紙吹雪。発生源ごとに色を2つずつ順に使う。*/
		{ 4, 0.6f, 55.0f, 0.7f,  1024, 0.45f, 1.0f, 21.0f, "#ff4fa0 #ffffff #4fc3ff #ffe14f #9c6bff #ffffff #ffd166 #ff4fa0" },
		/* 金テープ。*/
		{ 3, 0.4f, 60.0f, 0.6f,  110,  0.30f, 1.2f, 21.0f, "#ffd27a #e8e8f0" },
		/* 火花。1つめが熱い色、2つめが冷めた色。*/
		{ 6, 3.0f, 55.0f, 0.18f, 600,  0.08f, 2.2f, 1.6f,  "#fff4d0 #ff7a1a" },
		/* 雪。発生源はステージと客席の上の箱を前後に分けたもの。fPower は落ちる速さ、fDuration は降らせ続ける秒数。*/
		{ 4, 600.0f, 2.5f, 0.28f, 700, 0.0f, 0.45f, 30.0f, "#ffffff #eaf4ff" },
		/* イルミネーションの並木。count は片側の本数(奥にも count+1 本並べる)。fDuration は灯す秒数。*/
		{ 3, 600.0f, 0.0f, 0.38f, 900, 0.0f, 1.3f, 0.3f, "#a9dcff #ffffff" },
		/* イルミネーションのクリスマスツリー。*/
		{ 1, 600.0f, 0.0f, 0.45f, 1000, 0.0f, 1.5f, 0.3f, "#ffc35a #fff0c0" },
		/* キラキラ。踊り手のまわりの箱。fPower は上へ漂う速さ。*/
		{ 3, 600.0f, 0.6f, 1.6f, 150, 0.0f, 3.0f, 3.0f, "#ffffff #fff2cc" },
		/* 地面を這うスモーク。発生源はステージと客席の床を前後に分けたもの。fPower は横へ流れる速さ、fSize は1粒の大きさ。*/
		/* 加算で何百粒も重なるので明るさはごく低く(0.22 では地面が真っ白に飛んだ。2026-11-25 実機)。*/
		{ 4, 600.0f, 1.2f, 10.0f, 160, 0.0f, 0.035f, 9.0f, "#9a90a8 #6e6680" },
		/* 炎の柱。1つめが根元の熱い色、2つめが先の色。fPower は立ちのぼる速さ。*/
		{ 2, 1.2f, 42.0f, 2.8f, 260, 0.0f, 1.4f, 0.8f, "#fff2b0 #ff4a10" },
		/* 光の滝。踊り手の後ろ。count は横に並べる発生源の数。fPower は落ちる速さ、fSize は粒の太さ。*/
		{ 2, 600.0f, 22.0f, 0.18f, 500, 0.0f, 1.1f, 4.0f, "#ffe9a8 #ffc24a" },
		/* 三日月。fSize は大きさ。*/
		{ 1, 600.0f, 0.0f, 34.0f, 1, 0.0f, 1.3f, 0.5f, "#fff3d2" },
	};
	static_assert(sizeof(aEffectDefault_) / sizeof(aEffectDefault_[0]) == static_cast<size_t>(nsApp::nsData::EnLiveEffect::Num), "特効の既定の数を EnLiveEffect に合わせること。");
	const float fGlitterHeight_ = 26.0f;			//! キラキラを出す箱の高さ(床から。踊り手の背丈がおよそ20)。
	const float fGlitterWidthRate_ = 1.2f;			//! キラキラを出す横幅(特効を並べる横幅に対する倍率)。
	const float fTreeHeight_ = 34.0f;				//! 並木の高さ(踊り手の背丈がおよそ20)。
	const float fTreeRadius_ = 9.0f;				//! 並木の枝の広がり。
	const float fTreeSideGap_ = 16.0f;				//! 並木を、踊り手の並びの横幅の外へ離す距離。
	const float fTreeBackGap_ = 14.0f;				//! 奥の並木を、床の奥の縁から離す距離。
	const float fTreeLightStagger_ = 0.05f;			//! 木を1本ずつずらして点ける秒数(端から順に灯って見える)。
	const float fXmasTreeHeight_ = 52.0f;			//! クリスマスツリーの高さ。
	const float fXmasTreeRadius_ = 13.0f;			//! クリスマスツリーの裾の半径。
	const float fXmasTreeBackGap_ = 26.0f;			//! クリスマスツリーを、床の奥の縁から離す距離。
	const float fSnowHeight_ = 60.0f;				//! 雪を降らせる箱の高さ(床から)。
	const float fSnowWidthRate_ = 1.6f;				//! 雪を降らせる横幅(特効を並べる横幅に対する倍率。客席の上まで広げる)。
	const float fSnowFrontReach_ = 25.0f;			//! 雪を降らせる範囲を、床の前の縁から客席側へ広げる距離。
	const float fFogHeight_ = 1.5f;					//! スモークの粒の中心を散らす高さ(床から。粒の下半分は消すので、床すれすれに置く)。
	const float fFogWidthRate_ = 2.2f;				//! スモークを立ち込めさせる横幅(特効を並べる横幅に対する倍率)。
	const float fFogFrontReach_ = 30.0f;			//! スモークを、床の前の縁から客席側へ広げる距離。
	const float fFlameBaseRadius_ = 0.8f;			//! 炎の柱の根元の広がり(半径)。
	const float fFallHeight_ = 50.0f;				//! 光の滝の高さ(床から。奥の高いトラスのあたりから落とす)。
	const float fFallBackGap_ = 4.0f;				//! 光の滝を、床の奥の縁から離す距離。
	const float fFallDepth_ = 2.0f;					//! 光の滝の前後の厚み(半分)。
	const float fMoonRight_ = 90.0f;				//! 三日月の既定の場所: 横の中心から右へ。
	const float fMoonHeight_ = 150.0f;				//! 三日月の既定の場所: 高さ。
	const float fMoonBack_ = 250.0f;				//! 三日月の既定の場所: 床の奥の縁からさらに奥へ。
	const float fEffectLaunchTilt_ = 0.35f;			//! 紙吹雪・金テープを、ステージの奥(または手前)へ傾けて打ち出す割合。
	const float fEffectEdgeInset_ = 1.0f;			//! 発生源を、床の縁から内側へ入れる距離。
	const float fEffectFloorLift_ = 0.6f;			//! 発生源の高さ(床より少し上。紙吹雪の打ち出す位置のばらつきが床に潜らないように)。
	const float fEffectWidthRate_ = 0.6f;			//! 発生源を並べる横幅(床の横の余白のうち、使う割合)。
	const unsigned int uEffectSeedBase_ = 1009u;	//! 特効の乱数の種の始まり。

	/* 踊り手に当てる、そのほかの光。*/
	const int iFollowSlotBegin_ = 4;				//! フォロースポットに使う最初のスポットライトの番号。
	const int iFollowSlotCount_ = 3;				//! フォロースポットに使うスポットライトの数(4〜6番)。
	const int aiBeamSpotSlot_[2] = { 7, 8 };		//! ビームに合わせて動かすスポットライトの番号。
	const int iUnusedSpotSlot_ = 9;					//! ライブ中は消しておくスポットライトの番号(懐中電灯)。
	const int iSceneLightCount_ = 10;				//! シーンの点光源・スポットライトの数。
	const float fFollowHeightRate_ = 2.6f;			//! フォロースポットの高さ(いちばん高い背丈に対する倍率)。
	const float fFollowBackDistance_ = 45.0f;		//! フォロースポットを、前の列からどれだけ手前に置くか。
	const float fFollowRadiusRate_ = 0.4f;			//! フォロースポットの光の輪の半径(背丈に対する倍率)。
	const float fFollowRangeRate_ = 1.6f;			//! フォロースポットの届く距離(人までの距離に対する倍率)。
	const float fFollowBlackoutRate_ = 1.2f;		//! 暗転中のフォロースポットの明るさの倍率(暗い中でセンターだけ浮かせる)。
	const float fBeamSpotAngleRate_ = 1.8f;			//! ビームに合わせたスポットの広がり(ビームの広がりに対する倍率)。床の輪より少し広く色づける。
	const float fBeamSpotMinAngle_ = 0.1f;			//! そのスポットの広がりの最小(ラジアン)。
	const float fFootLightY_ = 2.0f;				//! 足元の光の高さ。
	const float fFootRangeRate_ = 2.6f;				//! 足元の光の届く距離(並べた間隔に対する倍率)。
	const float fFootMinRangeRate_ = 1.6f;			//! 足元の光の届く距離の最小(背丈に対する倍率)。顔まで届くように。
	const Vector3 vSparkGlowColor_ = { 1.0f, 0.5f, 0.15f };	//! 火花が出ている間に足元の光へ足す色。

	/**
	 * @brief 小数部分(0〜1)。
	 */
	float Fraction(float fValue)
	{
		return fValue - floorf(fValue);
	}

	/**
	 * @brief 向きを、左右と上下に振る。
	 * @param vDirection 回す向き。
	 * @param fPanRadian 左右に振る角度。
	 * @param fTiltRadian 上下(前後)に振る角度。
	 * @return 回した向き。
	 * @details 左右に振る軸は、横向きの光なら世界の上の軸、真上・真下を向いた光なら前後の軸にし、その間はなめらかに混ぜる。
	 *          世界の上の軸だけだと、真上・真下を向いた光(真上のトラス・床から突き上げる光)は回しても向きが変わらないため。
	 *          上下は、振る軸と向きの両方に直交する軸まわりに回す。
	 */
	Vector3 RotateDirection(const Vector3& vDirection, float fPanRadian, float fTiltRadian)
	{
		using namespace DirectX;
		const XMVECTOR vBase = XMVector3Normalize(XMVectorSet(vDirection.x, vDirection.y, vDirection.z, 0.0f));
		const float fVertical = fabsf(XMVectorGetY(vBase));
		const XMVECTOR vPanAxis = XMVector3Normalize(XMVectorSet(0.0f, 1.0f - fVertical, fVertical, 0.0f));
		XMVECTOR v = vBase;

		const XMVECTOR vTiltAxis = XMVector3Cross(vPanAxis, v);
		if (XMVectorGetX(XMVector3LengthSq(vTiltAxis)) > 1.0e-6f)
			v = XMVector3Rotate(v, XMQuaternionRotationAxis(XMVector3Normalize(vTiltAxis), fTiltRadian));

		v = XMVector3Rotate(v, XMQuaternionRotationAxis(vPanAxis, fPanRadian));
		v = XMVector3Normalize(v);
		return Vector3(XMVectorGetX(v), XMVectorGetY(v), XMVectorGetZ(v));
	}

	/**
	 * @brief 色の並びから i 番目の色を取り出す(足りなければ頭へ戻る。空なら白)。
	 */
	Vector3 PickColor(const std::vector<float>& vecColors, int iIndex)
	{
		const int iCount = static_cast<int>(vecColors.size() / 3);
		if (iCount <= 0)
			return Vector3(1.0f, 1.0f, 1.0f);

		const int i = ((iIndex % iCount) + iCount) % iCount;
		return Vector3(vecColors[i * 3 + 0], vecColors[i * 3 + 1], vecColors[i * 3 + 2]);
	}

	/**
	 * @brief きっかけが、灯体のまとまりに効くか。groups が空なら全部に効く。名前の頭が一致すれば効く("side" は "sideL" にも効く)。
	 */
	bool IsCueForRig(const nsApp::nsData::LiveLightCue& stCue, const std::string& sRigName)
	{
		if (stCue.vecGroups_.empty())
			return true;

		for (const std::string& sGroup : stCue.vecGroups_)
		{
			if (sRigName.compare(0, sGroup.size(), sGroup) == 0)
				return true;
		}

		return false;
	}
}


namespace nsApp
{
	namespace nsScene
	{
		LiveLightShow::~LiveLightShow()
		{
			/* ゲームを終えるときは描画エンジンがもう無いので触らない。*/
			if (g_renderingEngine == nullptr)
				return;

			/* 描画エンジンに残さない。*/
			if (bIsStageRegistered_)
				g_renderingEngine->SetStageLightObject(nullptr);
			if (bIsPenlightRegistered_)
				g_renderingEngine->SetPenlightObject(nullptr);

			/* シーンの光を来たときの状態へ戻す(ほかのシーンも同じ光を使うため)。*/
			if (bIsLightSaved_)
				g_renderingEngine->GetLight() = stSavedLight_;
		}


		void LiveLightShow::Begin(const nsData::LiveLightStatus& stStatus, const Vector3& vStageMin, const Vector3& vStageMax, float fLiveSecond)
		{
			if (bIsBegun_)
				return;

			stStatus_ = stStatus;

			/* 踊り手の並び。狭すぎると照明が詰まって見えるので、最小の広さを決めておく。*/
			fCenterX_ = (vStageMin.x + vStageMax.x) * 0.5f;
			fHalfWidth_ = (std::max)(fMinHalfWidth_, (vStageMax.x - vStageMin.x) * 0.5f);
			fFrontZ_ = vStageMin.z;
			fDepth_ = (std::max)(fMinDepth_, vStageMax.z - vStageMin.z);
			fStageHeight_ = vStageMax.y;

			/* シーンの光を控えてから、ライブ用に暗くする(照明の色を目立たせる)。*/
			stSavedLight_ = g_renderingEngine->GetLight();
			bIsLightSaved_ = true;
			const float fAmbient = stStatus_.fAmbient_;
			Vector3 vLightDirection(0.0f, -1.0f, 1.0f);
			vLightDirection.Normalize();
			g_renderingEngine->SetDirectionalLight(vLightDirection, Vector3(fAmbient, fAmbient, fAmbient));
			g_renderingEngine->SetAmbientLight(Vector3(fAmbient, fAmbient, fAmbient * 1.2f));
			g_renderingEngine->SetHemLight(Vector3::Zero, Vector3(fAmbient * 0.3f, fAmbient * 0.3f, fAmbient * 0.6f), Vector3::AxisY);
			for (int i = 0; i < iSceneLightCount_; i++)
			{
				g_renderingEngine->SetPointLight(i, Vector3::Zero, Vector3::Zero, 0.0f);
				g_renderingEngine->SetSpotLight(i, Vector3::Zero, Vector3::Zero, 0.0f, Vector3(0.0f, -1.0f, 0.0f), 0.0f);
			}

			/* ステージ・灯体・客席を組み立てる。きっかけが無ければ自動の演出を組む。*/
			BuildStage();
			BuildFixtures();
			if (stStatus_.vecCues_.empty())
				BuildAutoCues(fLiveSecond);
			BuildEffects();

			RenderTarget& stMainRenderTarget = g_renderingEngine->GetMainRenderTarget();
			if (stStageRender_.Init(static_cast<int>((std::max)(static_cast<size_t>(1), vecFixtures_.size())), stMainRenderTarget.GetColorBufferFormat(), stMainRenderTarget.GetDepthBufferFormat()))
			{
				g_renderingEngine->SetStageLightObject(&stStageRender_);
				bIsStageRegistered_ = true;
			}
			BuildAudience();

			bIsBegun_ = true;
			Update(0.0f, 0.0f);
		}


		void LiveLightShow::Update(float fSecond, float fDeltaTime)
		{
			if (!bIsBegun_)
				return;
			fLastDeltaTime_ = fDeltaTime;

			/* 拍。曲の頭の無音などは beatOffset で合わせる。*/
			const float fBeat = (std::max)(0.0f, fSecond - stStatus_.fBeatOffset_) * stStatus_.fBpm_ / 60.0f;

			/* 灯体ごとに、今と1つ前のきっかけの見え方を求め、切り替えの途中なら混ぜる。*/
			vecBeams_.resize(vecFixtures_.size());
			for (size_t i = 0; i < vecFixtures_.size(); i++)
			{
				const Fixture& stFixture = vecFixtures_[i];
				const nsData::LiveLightRig& stRig = stStatus_.vecRigs_[stFixture.iRig_];
				const nsData::LiveLightCue* pPrev = nullptr;
				const nsData::LiveLightCue* pCue = FindCue(stFixture.iRig_, fSecond, pPrev);

				FixtureLook stLook;
				stLook.vDirection_ = stFixture.vBaseDirection_;
				if (pCue != nullptr)
				{
					stLook = EvaluateCue(stFixture, *pCue, fBeat);
					const float fBlend = (pCue->fFade_ > 0.0f) ? (std::min)(1.0f, (fSecond - pCue->fTime_) / pCue->fFade_) : 1.0f;
					if (pPrev != nullptr && fBlend < 1.0f)
					{
						const FixtureLook stPrevLook = EvaluateCue(stFixture, *pPrev, fBeat);
						stLook.vDirection_.Lerp(fBlend, stPrevLook.vDirection_, stLook.vDirection_);
						stLook.vDirection_.Normalize();
						stLook.vColor_.Lerp(fBlend, stPrevLook.vColor_, stLook.vColor_);
						stLook.fIntensity_ = stPrevLook.fIntensity_ + (stLook.fIntensity_ - stPrevLook.fIntensity_) * fBlend;
					}
				}

				/* レーザーは広がらない細い線にし、床に光の輪を落とさない。*/
				StageLightRender::Beam& stBeam = vecBeams_[i];
				stBeam.origin = { stFixture.vOrigin_.x, stFixture.vOrigin_.y, stFixture.vOrigin_.z };
				stBeam.direction = { stLook.vDirection_.x, stLook.vDirection_.y, stLook.vDirection_.z };
				stBeam.length = stRig.fLength_;
				stBeam.tanHalfAngle = stRig.bIsLaser_ ? 0.0f : tanf(Math::DegToRad(stRig.fBeamAngle_ * 0.5f));
				stBeam.color = { stLook.vColor_.x, stLook.vColor_.y, stLook.vColor_.z, stLook.fIntensity_ * fBeamBrightness_ * fDim_ };
				stBeam.params = { stRig.fWidth_, stRig.fHeadSize_, stRig.bIsLaser_ ? 0.0f : 1.0f, stRig.bIsLaser_ ? StageLightRender::BEAM_KIND_LASER : StageLightRender::BEAM_KIND_CONE };
			}

			stStageRender_.SetBeams(vecBeams_);
			stStageRender_.SetTime(fSecond);

			/* 特効。火花が噴いている間は足元の光を橙に揺らす。*/
			const float fSparkGlow = UpdateEffects(fSecond);

			/* 踊り手に当てる光と LED ウォールは、いちばん目立つまとまり(1つめ)の今のきっかけに合わせる。*/
			const nsData::LiveLightCue* pPrev = nullptr;
			UpdateKeyLights(stStatus_.vecRigs_.empty() ? nullptr : FindCue(0, fSecond, pPrev), fBeat, fSparkGlow, fSecond);

			/* ペンライトを揺らし、決まった時刻に色を変える。*/
			if (bIsPenlightRegistered_)
			{
				stPenlightRender_.Update(fDeltaTime);
				UpdateAudienceSwitches(fSecond);
			}
		}


		void LiveLightShow::UpdateAudienceSwitches(float fSecond)
		{
			if (stStatus_.vecAudienceSwitches_.empty() || vecAudienceInstances_.empty())
				return;

			/*
			 * 1本ずつ、今どのきっかけの色になっているかを求める。人によって少しずつ遅れて変える(spread の中で散らす)。
			 * 変わった本があったときだけ GPU へ送り直す。曲を戻したとき(時刻が減ったとき)も同じ計算で元の色に戻る。
			 */
			bool bIsChanged = false;
			for (size_t i = 0; i < vecAudienceInstances_.size(); i++)
			{
				int iSwitch = -1;
				for (int j = 0; j < static_cast<int>(stStatus_.vecAudienceSwitches_.size()); j++)
				{
					const nsData::LiveAudienceSwitch& stSwitch = stStatus_.vecAudienceSwitches_[j];
					if (fSecond >= stSwitch.fTime_ + stSwitch.fSpread_ * vecAudienceDelay_[i])
						iSwitch = j;
				}
				if (iSwitch == vecAudienceSwitchIndex_[i])
					continue;

				vecAudienceSwitchIndex_[i] = iSwitch;
				bIsChanged = true;
				PenlightRender::Instance& stInstance = vecAudienceInstances_[i];
				if (iSwitch < 0)
				{
					stInstance.color = vecAudienceBaseColors_[i];
					continue;
				}

				/* 色は本ごとに決まった乱数で選ぶ(同じ本は何度変えても同じ番目の色)。*/
				const nsData::LiveAudienceSwitch& stSwitch = stStatus_.vecAudienceSwitches_[iSwitch];
				const int iColorCount = static_cast<int>(stSwitch.vecColors_.size() / 3);
				const Vector3 vColor = PickColor(stSwitch.vecColors_, static_cast<int>(vecAudienceColorPick_[i] * iColorCount));
				stInstance.color = { vColor.x, vColor.y, vColor.z, fAudienceIntensity_ * stSwitch.fIntensity_ * stStatus_.fAudienceIntensity_ };
			}

			if (bIsChanged)
				stPenlightRender_.UpdateInstances(vecAudienceInstances_);
		}


		void LiveLightShow::BeginFinale(float fSecond, bool bIsEffectEnabled)
		{
			if (!bIsBegun_)
				return;

			/* 全部のまとまりを、白い全灯で止める。時刻の順を保つため、足したあと並べ直す。*/
			nsData::LiveLightCue stCue;
			stCue.fTime_ = fSecond;
			stCue.enPattern_ = nsData::EnLightPattern::Still;
			stCue.vecColors_ = nsData::LiveLightTable::ParseColors(sFinaleColors_);
			stCue.fIntensity_ = fFinaleIntensity_;
			stCue.fFade_ = fFinaleFade_;
			stStatus_.vecCues_.push_back(stCue);
			std::stable_sort(stStatus_.vecCues_.begin(), stStatus_.vecCues_.end(), [](const nsData::LiveLightCue& a, const nsData::LiveLightCue& b) { return a.fTime_ < b.fTime_; });

			/* 締めの特効。前後から紙吹雪、前から金テープ、前後から火花。*/
			if (!bIsEffectEnabled)
				return;

			const auto AddEffect = [this, fSecond](nsData::EnLiveEffect enType, bool bIsBack)
				{
					nsData::LiveEffectCue stEffect;
					stEffect.fTime_ = fSecond;
					stEffect.enType_ = enType;
					stEffect.bIsBack_ = bIsBack;
					stStatus_.vecEffects_.push_back(stEffect);
				};
			AddEffect(nsData::EnLiveEffect::Confetti, false);
			AddEffect(nsData::EnLiveEffect::Confetti, true);
			AddEffect(nsData::EnLiveEffect::Tape, false);
			AddEffect(nsData::EnLiveEffect::Sparks, false);
			AddEffect(nsData::EnLiveEffect::Sparks, true);
			BuildEffects();
		}


		void LiveLightShow::BuildStage()
		{
			StageLightRender::Settings& stSettings = stStageRender_.GetSettings();
			const nsData::LiveLightStatus& s = stStatus_;

			/* 背景と床の色。*/
			stSettings.backdropTop = { s.afBackdropTop_[0], s.afBackdropTop_[1], s.afBackdropTop_[2], 1.0f };
			stSettings.backdropBottom = { s.afBackdropBottom_[0], s.afBackdropBottom_[1], s.afBackdropBottom_[2], 1.0f };
			stSettings.floorColor = { s.afFloorColor_[0], s.afFloorColor_[1], s.afFloorColor_[2], 1.0f };
			stSettings.edgeColor = { s.afEdgeColor_[0], s.afEdgeColor_[1], s.afEdgeColor_[2], s.afEdgeColor_[3] };
			stSettings.hazeDensity = s.fHaze_;
			stSettings.poolIntensity = s.fPoolIntensity_;

			/* 床は並びの横と後ろへ広げ、前は前の列から少し出した所を縁にする。*/
			const float fFloorX0 = fCenterX_ - fHalfWidth_ - s.fFloorMargin_;
			const float fFloorX1 = fCenterX_ + fHalfWidth_ + s.fFloorMargin_;
			const float fFloorZ0 = fFrontZ_ - s.fFrontMargin_;
			const float fFloorZ1 = fFrontZ_ + fDepth_ + s.fFloorMargin_;
			stSettings.floorRect = { fFloorX0, fFloorZ0, fFloorX1, fFloorZ1 };
			stSettings.floorY = 0.0f;
			stSettings.drawFloor = s.bIsFloorEnabled_;

			/* LED ウォールは床の奥の端に立てる。*/
			stSettings.drawWall = s.bIsWallEnabled_;
			stSettings.wallZ = fFloorZ1;
			stSettings.wallRect = { fFloorX0, 1.0f, fFloorX1, (std::max)(2.0f, s.fWallHeight_) };
			stSettings.wallIntensity = s.fWallIntensity_;
			stSettings.wallSpeed = s.fWallSpeed_;
			stSettings.wallCellSize = s.fWallCellSize_;
		}


		void LiveLightShow::BuildFixtures()
		{
			/* まとまりごとに、1台目から最後まで等間隔に並べ、照らす所へ向ける。*/
			vecFixtures_.clear();
			for (int iRig = 0; iRig < static_cast<int>(stStatus_.vecRigs_.size()); iRig++)
			{
				const nsData::LiveLightRig& stRig = stStatus_.vecRigs_[iRig];
				const Vector3 vFrom = ToWorld(stRig.afFrom_);
				const Vector3 vTo = ToWorld(stRig.afTo_);
				const Vector3 vAim = ToWorld(stRig.afAim_);
				for (int i = 0; i < stRig.iCount_; i++)
				{
					Fixture stFixture;
					stFixture.iRig_ = iRig;
					stFixture.iIndex_ = i;
					stFixture.iCount_ = stRig.iCount_;
					const float fRate = (stRig.iCount_ > 1) ? static_cast<float>(i) / static_cast<float>(stRig.iCount_ - 1) : 0.5f;
					stFixture.vOrigin_.Lerp(fRate, vFrom, vTo);

					/* 照らす所は、灯体の横の位置に合わせて散らす(全員が1点に集まらないように)。*/
					Vector3 vTarget = vAim;
					vTarget.x += (stFixture.vOrigin_.x - vAim.x) * stRig.fAimSpread_;
					Vector3 vDirection = vTarget - stFixture.vOrigin_;
					if (vDirection.LengthSq() < 1.0e-6f)
						vDirection = Vector3(0.0f, -1.0f, 0.0f);
					vDirection.Normalize();

					/* 扇に開く。1台目が左端、最後が右端(同じ場所に並べたレーザーが放射状に広がる)。*/
					const float fFanSide = (stRig.iCount_ > 1) ? fRate * 2.0f - 1.0f : 0.0f;
					stFixture.vBaseDirection_ = RotateDirection(vDirection, Math::DegToRad(stRig.fFanAngle_ * 0.5f) * fFanSide, 0.0f);
					vecFixtures_.push_back(stFixture);
				}
			}

			/*
			 * 踊り手を照らすスポットを合わせて動かす灯体。レーザーでない最初のまとまりの、
			 * 左寄り(1/4)と右寄り(3/4)の2台にする(ビームが当たって見える所を、実際に色づける)。
			 */
			aiBeamSpotFixture_[0] = -1;
			aiBeamSpotFixture_[1] = -1;
			int iFirst = 0;
			for (int iRig = 0; iRig < static_cast<int>(stStatus_.vecRigs_.size()); iRig++)
			{
				const nsData::LiveLightRig& stRig = stStatus_.vecRigs_[iRig];
				if (!stRig.bIsLaser_)
				{
					aiBeamSpotFixture_[0] = iFirst + stRig.iCount_ / 4;
					aiBeamSpotFixture_[1] = iFirst + (stRig.iCount_ * 3) / 4;
					if (aiBeamSpotFixture_[1] >= iFirst + stRig.iCount_)
						aiBeamSpotFixture_[1] = iFirst + stRig.iCount_ - 1;
					break;
				}
				iFirst += stRig.iCount_;
			}
		}


		void LiveLightShow::BuildAudience()
		{
			/* 本数や色が無ければ出さない。*/
			if (stStatus_.iAudienceCount_ <= 0 || stStatus_.vecAudienceColors_.size() < 3)
				return;

			/*
			 * 客席は床の前の縁より手前、ステージより低い所。カメラの手前までは広げない(画面を塞ぐため)。
			 * 並びは毎回同じになるよう、決まった種で散らす。
			 */
			const float fEdgeZ = fFrontZ_ - stStatus_.fFrontMargin_;
			const float fCameraZ = g_camera3D->GetPosition().z;
			const float fAudienceDepth = (std::max)(4.0f, (fEdgeZ - fAudienceGap_ - fCameraZ) * fAudienceDepthRate_);
			const float fHalfWidth = (fHalfWidth_ + stStatus_.fFloorMargin_) * fAudienceWidthRate_;
			std::mt19937 stRandom(uAudienceSeed_);
			std::uniform_real_distribution<float> stUnit(0.0f, 1.0f);
			const int iColorCount = static_cast<int>(stStatus_.vecAudienceColors_.size() / 3);

			std::vector<PenlightRender::Instance> vecInstance;
			vecInstance.reserve(stStatus_.iAudienceCount_);
			for (int i = 0; i < stStatus_.iAudienceCount_; i++)
			{
				PenlightRender::Instance stInstance;
				stInstance.position = { fCenterX_ + (stUnit(stRandom) * 2.0f - 1.0f) * fHalfWidth, stStatus_.fAudienceY_, fEdgeZ - fAudienceGap_ - stUnit(stRandom) * fAudienceDepth };
				if (stStatus_.bHasAudienceArea_)
				{
					/* 範囲が書かれていれば、その中に散らす。ステージ側(z1)から離れるほど rise だけ高くする(階段状の客席)。*/
					const float* afArea = stStatus_.afAudienceArea_;
					const float fNearZ = (std::max)(afArea[1], afArea[3]);
					stInstance.position.x = afArea[0] + (afArea[2] - afArea[0]) * stUnit(stRandom);
					stInstance.position.z = afArea[1] + (afArea[3] - afArea[1]) * stUnit(stRandom);
					stInstance.position.y = stStatus_.fAudienceY_ + (fNearZ - stInstance.position.z) * stStatus_.fAudienceRise_;
				}
				stInstance.phase = stUnit(stRandom) * fTwoPi_;
				const float fColorPick = stUnit(stRandom);
				const Vector3 vColor = PickColor(stStatus_.vecAudienceColors_, static_cast<int>(fColorPick * iColorCount));
				stInstance.color = { vColor.x, vColor.y, vColor.z, fAudienceIntensity_ * stStatus_.fAudienceIntensity_ };
				vecInstance.push_back(stInstance);
			}

			/*
			 * 途中で色を変えるときのために、元の色と、1本ずつの色の選び方・遅れを覚えておく。
			 * 並びの乱数とは別の種にする(きっかけを足しても並びが変わらないように)。
			 */
			vecAudienceInstances_ = vecInstance;
			vecAudienceBaseColors_.clear();
			vecAudienceColorPick_.clear();
			vecAudienceDelay_.clear();
			vecAudienceSwitchIndex_.assign(vecInstance.size(), -1);
			std::mt19937 stSwitchRandom(uAudienceSeed_ + 1u);
			for (const PenlightRender::Instance& stInstance : vecInstance)
			{
				vecAudienceBaseColors_.push_back(stInstance.color);
				vecAudienceColorPick_.push_back(stUnit(stSwitchRandom));
				vecAudienceDelay_.push_back(stUnit(stSwitchRandom));
			}

			RenderTarget& stMainRenderTarget = g_renderingEngine->GetMainRenderTarget();
			if (!stPenlightRender_.Init(vecInstance, stMainRenderTarget.GetColorBufferFormat(), stMainRenderTarget.GetDepthBufferFormat()))
				return;

			g_renderingEngine->SetPenlightObject(&stPenlightRender_);
			bIsPenlightRegistered_ = true;
		}


		void LiveLightShow::BuildAutoCues(float fLiveSecond)
		{
			/* 特効のきっかけが書かれていなければ、照明の盛り上がりに合わせて特効も組む。*/
			const bool bIsAutoEffect = stStatus_.vecEffects_.empty() || stStatus_.bIsAutoEffectKept_;	/* keepAuto なら、書いた特効に足す。*/
			auto AddEffect = [this](float fTime, nsData::EnLiveEffect enType, bool bIsBack)
				{
					nsData::LiveEffectCue stEffect;
					stEffect.fTime_ = fTime;
					stEffect.enType_ = enType;
					stEffect.bIsBack_ = bIsBack;
					stStatus_.vecEffects_.push_back(stEffect);
				};

			/* 8小節ごとに区切り、0番は曲の頭だけ、1番から先を繰り返す。*/
			const float fSegmentSecond = fAutoCueBars_ * fBeatsPerBar_ * 60.0f / stStatus_.fBpm_;
			const float fEndSecond = (fLiveSecond > 0.0f) ? fLiveSecond : fAutoCueMinSecond_;
			const int iSegmentKind = static_cast<int>(sizeof(aAutoSegment_) / sizeof(aAutoSegment_[0]));
			int iSegment = 0;
			for (float fTime = 0.0f; fTime < fEndSecond; fTime += fSegmentSecond)
			{
				/* 同じ時刻に並べると、後に置いたものがそのまとまりの今のきっかけになる(FindCue)。*/
				const float fCueTime = stStatus_.fBeatOffset_ + fTime;
				for (const AutoLayer& stLayer : aAutoLayer_)
				{
					if (stLayer.iSegment != iSegment)
						continue;

					nsData::LiveLightCue stCue;
					stCue.fTime_ = fCueTime;
					stCue.enPattern_ = stLayer.enPattern;
					stCue.vecColors_ = nsData::LiveLightTable::ParseColors(stLayer.pColors);
					stCue.fSpeed_ = stLayer.fSpeed;
					stCue.fIntensity_ = stLayer.fIntensity;
					stCue.fFade_ = fAutoCueFade_;
					stCue.bBeatFlash_ = stLayer.bBeatFlash;
					stCue.bColorChase_ = stLayer.bColorChase;
					std::istringstream stGroups(stLayer.pGroups);
					std::string sGroup;
					while (stGroups >> sGroup)
						stCue.vecGroups_.push_back(sGroup);
					stStatus_.vecCues_.push_back(stCue);
				}

				if (bIsAutoEffect)
				{
					const AutoSegment& stSegment = aAutoSegment_[iSegment];
					if (stSegment.bSparksFront)
						AddEffect(fCueTime, nsData::EnLiveEffect::Sparks, false);
					if (stSegment.bSparksBack)
						AddEffect(fCueTime, nsData::EnLiveEffect::Sparks, true);
					if (stSegment.bConfetti)
					{
						AddEffect(fCueTime, nsData::EnLiveEffect::Confetti, false);
						AddEffect(fCueTime, nsData::EnLiveEffect::Tape, false);
					}
				}

				iSegment = (iSegment + 1 < iSegmentKind) ? iSegment + 1 : 1;
			}

			/* 長さが分かっていれば、終わりの少し前に締めの紙吹雪と火花を打つ。*/
			if (bIsAutoEffect && fLiveSecond >= fAutoFinaleMinSecond_)
			{
				const float fFinale = fLiveSecond - fAutoFinaleLeadSecond_;
				AddEffect(fFinale, nsData::EnLiveEffect::Confetti, false);
				AddEffect(fFinale, nsData::EnLiveEffect::Confetti, true);
				AddEffect(fFinale, nsData::EnLiveEffect::Tape, false);
				AddEffect(fFinale, nsData::EnLiveEffect::Sparks, false);
				AddEffect(fFinale, nsData::EnLiveEffect::Sparks, true);
			}
		}


		void LiveLightShow::BuildEffects()
		{
			vecEmitterPlan_.clear();
			if (!stStatus_.bIsEffectEnabled_)
				return;

			/* 発生源は床の前(または奥)の縁に、横へ等間隔に並べる。*/
			const nsData::LiveLightStatus& s = stStatus_;
			const float fHalfRowWidth = fHalfWidth_ + s.fFloorMargin_ * fEffectWidthRate_;
			const float fFrontEdgeZ = fFrontZ_ - s.fFrontMargin_ + fEffectEdgeInset_;
			const float fBackEdgeZ = fFrontZ_ + fDepth_ + s.fFloorMargin_ * 0.5f;
			unsigned int uSeed = uEffectSeedBase_;
			for (const nsData::LiveEffectCue& stEffect : s.vecEffects_)
			{
				const EffectDefault& stDefault = aEffectDefault_[static_cast<int>(stEffect.enType_)];
				const int iCount = (stEffect.iCount_ > 0) ? stEffect.iCount_ : stDefault.iEmitterCount;
				const float fDuration = (stEffect.fDuration_ > 0.0f) ? stEffect.fDuration_ : stDefault.fDuration;
				const float fPower = (stEffect.fPower_ > 0.0f) ? stEffect.fPower_ : stDefault.fPower;
				const float fSize = (stEffect.fSize_ > 0.0f) ? stEffect.fSize_ : stDefault.fSize;
				const std::vector<float> vecColors = stEffect.vecColors_.empty() ? nsData::LiveLightTable::ParseColors(stDefault.pColors) : stEffect.vecColors_;
				const bool bIsSpark = stEffect.enType_ == nsData::EnLiveEffect::Sparks;
				const bool bIsConfetti = stEffect.enType_ == nsData::EnLiveEffect::Confetti;
				const float fEdgeZ = stEffect.bIsBack_ ? fBackEdgeZ : fFrontEdgeZ;

				/*
				 * 雪は床の縁に並べず、ステージと客席の上の箱を前後に分けて発生源にする(place は使わない)。
				 * 箱の中を上から降り続ける。前から奥へ等間隔に分けるので、count を増やすと全体が濃くなる。
				 */
				/*
				 * イルミネーションの木は、動かない光の粒を木の形に並べる(place は使わない)。
				 * 並木はステージの左右に count 本ずつ・奥に count+1 本、クリスマスツリーは奥の真ん中に1本。
				 * 端から順に少しずつずらして点ける(消える時も同じ順)。
				 */
				if (stEffect.enType_ == nsData::EnLiveEffect::Trees || stEffect.enType_ == nsData::EnLiveEffect::XmasTree)
				{
					const bool bIsXmas = stEffect.enType_ == nsData::EnLiveEffect::XmasTree;
					struct TreeSpot { float fX; float fZ; };
					std::vector<TreeSpot> vecSpots;
					if (bIsXmas)
					{
						vecSpots.push_back({ fCenterX_, fBackEdgeZ + fXmasTreeBackGap_ });
					}
					else
					{
						const float fSideX = fHalfRowWidth + fTreeSideGap_;
						const float fSideStep = (fBackEdgeZ - fFrontEdgeZ) / static_cast<float>((std::max)(1, iCount - 1));
						for (int i = 0; i < iCount; i++)
						{
							const float fZ = (iCount == 1) ? (fFrontEdgeZ + fBackEdgeZ) * 0.5f : fFrontEdgeZ + fSideStep * static_cast<float>(i);
							vecSpots.push_back({ fCenterX_ - fSideX, fZ });
							vecSpots.push_back({ fCenterX_ + fSideX, fZ });
						}
						const int iBackCount = iCount + 1;
						for (int i = 0; i < iBackCount; i++)
						{
							const float fRate = (iBackCount == 1) ? 0.5f : static_cast<float>(i) / static_cast<float>(iBackCount - 1);
							vecSpots.push_back({ fCenterX_ - fSideX + fSideX * 2.0f * fRate, fBackEdgeZ + fTreeBackGap_ });
						}
					}

					const Vector3 vColorA = PickColor(vecColors, 0);
					const Vector3 vColorB = PickColor(vecColors, 1);
					for (size_t i = 0; i < vecSpots.size(); i++)
					{
						PlannedEmitter stPlan;
						StageLightRender::Emitter& stEmitter = stPlan.stEmitter_;
						const float fStagger = static_cast<float>(i) * fTreeLightStagger_;
						stEmitter.position = { vecSpots[i].fX, 0.0f, vecSpots[i].fZ };
						stEmitter.extent = bIsXmas ? DirectX::XMFLOAT3(fXmasTreeRadius_, fXmasTreeHeight_, 1.0f) : DirectX::XMFLOAT3(fTreeRadius_, fTreeHeight_, 0.0f);
						stEmitter.startTime = stEffect.fTime_ + fStagger;
						stEmitter.duration = fDuration;
						stEmitter.colorA = { vColorA.x, vColorA.y, vColorA.z, stDefault.fIntensity * s.fEffectIntensity_ };
						stEmitter.colorB = { vColorB.x, vColorB.y, vColorB.z, static_cast<float>(uSeed) };
						/* 並木もクリスマスツリーも、描き方は同じ「イルミネーションの木」(形は extent.z で分ける)。*/
						stEmitter.params = { StageLightRender::EFFECT_TREE, static_cast<float>(stDefault.iParticleCount), 0.0f, fSize };
						stEmitter.launch = { 0.0f, 1.0f, 0.0f, 0.0f };
						stPlan.fEndSecond_ = stEmitter.startTime + fDuration + stDefault.fTailSecond;
						stPlan.bIsSpark_ = false;
						vecEmitterPlan_.push_back(stPlan);
						uSeed += 7u;
					}
					continue;
				}

				/* キラキラは、踊り手のまわりの箱を前後に分けて発生源にする(place は使わない)。*/
				if (stEffect.enType_ == nsData::EnLiveEffect::Glitter)
				{
					const Vector3 vColorA = PickColor(vecColors, 0);
					const Vector3 vColorB = PickColor(vecColors, 1);
					const float fSlabDepth = (fBackEdgeZ - fFrontEdgeZ) / static_cast<float>(iCount);
					for (int i = 0; i < iCount; i++)
					{
						PlannedEmitter stPlan;
						StageLightRender::Emitter& stEmitter = stPlan.stEmitter_;
						stEmitter.position = { fCenterX_, fGlitterHeight_ * 0.5f, fFrontEdgeZ + fSlabDepth * (static_cast<float>(i) + 0.5f) };
						stEmitter.extent = { fHalfRowWidth * fGlitterWidthRate_, fGlitterHeight_ * 0.5f, fSlabDepth * 0.5f };
						stEmitter.startTime = stEffect.fTime_;
						stEmitter.duration = fDuration;
						stEmitter.colorA = { vColorA.x, vColorA.y, vColorA.z, stDefault.fIntensity * s.fEffectIntensity_ };
						stEmitter.colorB = { vColorB.x, vColorB.y, vColorB.z, static_cast<float>(uSeed) };
						stEmitter.params = { StageLightRender::EFFECT_GLITTER, static_cast<float>(stDefault.iParticleCount), fPower, fSize };
						stEmitter.launch = { 0.0f, 1.0f, 0.0f, 0.0f };
						stPlan.fEndSecond_ = stEffect.fTime_ + fDuration + stDefault.fTailSecond;
						stPlan.bIsSpark_ = false;
						vecEmitterPlan_.push_back(stPlan);
						uSeed += 7u;
					}
					continue;
				}

				/* 三日月は1つだけ。position が書かれていればそこ、無ければ奥の右上の空。*/
				if (stEffect.enType_ == nsData::EnLiveEffect::Moon)
				{
					const Vector3 vColorA = PickColor(vecColors, 0);
					PlannedEmitter stPlan;
					StageLightRender::Emitter& stEmitter = stPlan.stEmitter_;
					stEmitter.position = stEffect.bHasPosition_
						? DirectX::XMFLOAT3(stEffect.afPosition_[0], stEffect.afPosition_[1], stEffect.afPosition_[2])
						: DirectX::XMFLOAT3(fCenterX_ + fMoonRight_, fMoonHeight_, fBackEdgeZ + fMoonBack_);
					stEmitter.extent = { 0.0f, 0.0f, 0.0f };
					stEmitter.startTime = stEffect.fTime_;
					stEmitter.duration = fDuration;
					stEmitter.colorA = { vColorA.x, vColorA.y, vColorA.z, stDefault.fIntensity * s.fEffectIntensity_ };
					stEmitter.colorB = { vColorA.x, vColorA.y, vColorA.z, static_cast<float>(uSeed) };
					stEmitter.params = { StageLightRender::EFFECT_MOON, 1.0f, 0.0f, fSize };
					stEmitter.launch = { 0.0f, 1.0f, 0.0f, 0.0f };
					stPlan.fEndSecond_ = stEffect.fTime_ + fDuration + stDefault.fTailSecond;
					stPlan.bIsSpark_ = false;
					vecEmitterPlan_.push_back(stPlan);
					uSeed += 7u;
					continue;
				}

				/*
				 * 地面を這うスモークは、雪と同じくステージと客席の床を前後に分けて発生源にする(place は使わない)。
				 * 粒は床すれすれに置き、横(少し奥)へゆっくり流す。
				 */
				if (stEffect.enType_ == nsData::EnLiveEffect::Fog)
				{
					const Vector3 vColorA = PickColor(vecColors, 0);
					const Vector3 vColorB = PickColor(vecColors, 1);
					const float fNearZ = fFrontEdgeZ - fFogFrontReach_;
					const float fSlabDepth = (fBackEdgeZ - fNearZ) / static_cast<float>(iCount);
					Vector3 vDrift(1.0f, 0.0f, 0.25f);
					vDrift.Normalize();
					for (int i = 0; i < iCount; i++)
					{
						PlannedEmitter stPlan;
						StageLightRender::Emitter& stEmitter = stPlan.stEmitter_;
						stEmitter.position = { fCenterX_, fFogHeight_ * 0.5f, fNearZ + fSlabDepth * (static_cast<float>(i) + 0.5f) };
						stEmitter.extent = { fHalfRowWidth * fFogWidthRate_, fFogHeight_ * 0.5f, fSlabDepth * 0.5f };
						stEmitter.startTime = stEffect.fTime_;
						stEmitter.duration = fDuration;
						stEmitter.colorA = { vColorA.x, vColorA.y, vColorA.z, stDefault.fIntensity * s.fEffectIntensity_ };
						stEmitter.colorB = { vColorB.x, vColorB.y, vColorB.z, static_cast<float>(uSeed) };
						stEmitter.params = { StageLightRender::EFFECT_FOG, static_cast<float>(stDefault.iParticleCount), fPower, fSize };
						stEmitter.launch = { vDrift.x, vDrift.y, vDrift.z, 0.0f };
						stPlan.fEndSecond_ = stEffect.fTime_ + fDuration + stDefault.fTailSecond;
						stPlan.bIsSpark_ = false;
						vecEmitterPlan_.push_back(stPlan);
						uSeed += 7u;
					}
					continue;
				}

				/* 光の滝は、踊り手の後ろ(床の奥の縁の少し奥)の高い所から落とす。横に count 個の発生源を並べる(place は使わない)。*/
				if (stEffect.enType_ == nsData::EnLiveEffect::Fall)
				{
					const Vector3 vColorA = PickColor(vecColors, 0);
					const Vector3 vColorB = PickColor(vecColors, 1);
					const float fFallHalfWidth = fHalfRowWidth * stEffect.fWidthRate_;
					const float fCellWidth = fFallHalfWidth * 2.0f / static_cast<float>(iCount);
					for (int i = 0; i < iCount; i++)
					{
						PlannedEmitter stPlan;
						StageLightRender::Emitter& stEmitter = stPlan.stEmitter_;
						const float fX = fCenterX_ - fFallHalfWidth + fCellWidth * (static_cast<float>(i) + 0.5f);
						stEmitter.position = { fX, fFallHeight_ * 0.5f, fBackEdgeZ + fFallBackGap_ };
						stEmitter.extent = { fCellWidth * 0.5f, fFallHeight_ * 0.5f, fFallDepth_ };
						stEmitter.startTime = stEffect.fTime_;
						stEmitter.duration = fDuration;
						stEmitter.colorA = { vColorA.x, vColorA.y, vColorA.z, stDefault.fIntensity * s.fEffectIntensity_ };
						stEmitter.colorB = { vColorB.x, vColorB.y, vColorB.z, static_cast<float>(uSeed) };
						stEmitter.params = { StageLightRender::EFFECT_FALL, static_cast<float>(stDefault.iParticleCount), fPower, fSize };
						stEmitter.launch = { 0.0f, -1.0f, 0.0f, 0.0f };
						stPlan.fEndSecond_ = stEffect.fTime_ + fDuration + fFallHeight_ / (std::max)(0.1f, fPower) * 1.5f;
						stPlan.bIsSpark_ = false;
						vecEmitterPlan_.push_back(stPlan);
						uSeed += 7u;
					}
					continue;
				}

				if (stEffect.enType_ == nsData::EnLiveEffect::Snow)
				{
					const Vector3 vColorA = PickColor(vecColors, 0);
					const Vector3 vColorB = PickColor(vecColors, 1);
					const float fNearZ = fFrontEdgeZ - fSnowFrontReach_;
					const float fSlabDepth = (fBackEdgeZ - fNearZ) / static_cast<float>(iCount);
					for (int i = 0; i < iCount; i++)
					{
						PlannedEmitter stPlan;
						StageLightRender::Emitter& stEmitter = stPlan.stEmitter_;
						stEmitter.position = { fCenterX_, fSnowHeight_ * 0.5f, fNearZ + fSlabDepth * (static_cast<float>(i) + 0.5f) };
						stEmitter.extent = { fHalfRowWidth * fSnowWidthRate_, fSnowHeight_ * 0.5f, fSlabDepth * 0.5f };
						stEmitter.startTime = stEffect.fTime_;
						stEmitter.duration = fDuration;
						stEmitter.colorA = { vColorA.x, vColorA.y, vColorA.z, stDefault.fIntensity * s.fEffectIntensity_ };
						stEmitter.colorB = { vColorB.x, vColorB.y, vColorB.z, static_cast<float>(uSeed) };
						stEmitter.params = { static_cast<float>(stEffect.enType_), static_cast<float>(stDefault.iParticleCount), fPower, fSize };
						stEmitter.launch = { 0.0f, -1.0f, 0.0f, 0.0f };
						stPlan.fEndSecond_ = stEffect.fTime_ + fDuration + fSnowHeight_ / (std::max)(0.1f, fPower) * 1.5f;
						stPlan.bIsSpark_ = false;
						vecEmitterPlan_.push_back(stPlan);
						uSeed += 7u;
					}
					continue;
				}

				/* 紙吹雪・金テープは並びの上へ降るよう、奥(奥の縁からなら手前)へ傾けて打ち出す。火花と炎は真上。*/
				const bool bIsFlame = stEffect.enType_ == nsData::EnLiveEffect::Flame;
				const bool bIsColumn = bIsSpark || bIsFlame;
				Vector3 vLaunch(0.0f, 1.0f, bIsColumn ? 0.0f : (stEffect.bIsBack_ ? -fEffectLaunchTilt_ : fEffectLaunchTilt_));
				vLaunch.Normalize();

				const float fRowHalfWidth = fHalfRowWidth * stEffect.fWidthRate_;	/* width で横幅を広げる(踊り手が少なくて狭いとき)。*/
				const float fCellWidth = fRowHalfWidth * 2.0f / static_cast<float>(iCount);
				for (int i = 0; i < iCount; i++)
				{
					PlannedEmitter stPlan;
					StageLightRender::Emitter& stEmitter = stPlan.stEmitter_;
					/* 炎は両端を含めて等間隔に置く(2本ならステージの左右の端。真ん中の踊り手に重ならないように)。*/
					float fX = fCenterX_ - fRowHalfWidth + fCellWidth * (static_cast<float>(i) + 0.5f);
					if (bIsFlame)
						fX = (iCount == 1) ? fCenterX_ : fCenterX_ - fRowHalfWidth + fRowHalfWidth * 2.0f * static_cast<float>(i) / static_cast<float>(iCount - 1);
					stEmitter.position = { fX, fEffectFloorLift_, fEdgeZ };
					stEmitter.extent = bIsSpark ? DirectX::XMFLOAT3(0.3f, 0.0f, 0.3f)
						: (bIsFlame ? DirectX::XMFLOAT3(fFlameBaseRadius_, 0.0f, fFlameBaseRadius_) : DirectX::XMFLOAT3(fCellWidth * 0.4f, 0.5f, 1.0f));
					stEmitter.startTime = stEffect.fTime_;
					stEmitter.duration = fDuration;

					/* 紙吹雪は発生源ごとに色を2つずつ順に使う(全体で色とりどりにする)。*/
					const int iColorBase = bIsConfetti ? i * 2 : 0;
					const Vector3 vColorA = PickColor(vecColors, iColorBase);
					const Vector3 vColorB = PickColor(vecColors, iColorBase + 1);
					stEmitter.colorA = { vColorA.x, vColorA.y, vColorA.z, stDefault.fIntensity * s.fEffectIntensity_ };
					stEmitter.colorB = { vColorB.x, vColorB.y, vColorB.z, static_cast<float>(uSeed) };
					/* 紙吹雪・金テープ・火花は EnLiveEffect の番号がシェーダーの種類と同じ。炎は番号が違うので EFFECT_FLAME を入れる。*/
					const float fKind = bIsFlame ? StageLightRender::EFFECT_FLAME : static_cast<float>(stEffect.enType_);
					stEmitter.params = { fKind, static_cast<float>(stDefault.iParticleCount), fPower, fSize };
					stEmitter.launch = { vLaunch.x, vLaunch.y, vLaunch.z, stDefault.fSpread };

					stPlan.fEndSecond_ = stEffect.fTime_ + fDuration + stDefault.fTailSecond;
					stPlan.bIsSpark_ = bIsColumn;	/* 火花と炎の間は、足元の光を橙に揺らす。*/
					vecEmitterPlan_.push_back(stPlan);
					uSeed += 7u;
				}
			}

			std::stable_sort(vecEmitterPlan_.begin(), vecEmitterPlan_.end(), [](const PlannedEmitter& a, const PlannedEmitter& b) { return a.stEmitter_.startTime < b.stEmitter_.startTime; });
		}


		float LiveLightShow::UpdateEffects(float fSecond)
		{
			/* 始まっていて、まだ粒が残っている発生源だけを渡す。上限を超えたら古いものから渡す。*/
			vecEmitters_.clear();
			float fSparkGlow = 0.0f;
			for (const PlannedEmitter& stPlan : vecEmitterPlan_)
			{
				const float fStart = stPlan.stEmitter_.startTime;
				if (fStart > fSecond)
					break;

				if (fSecond > stPlan.fEndSecond_)
					continue;

				if (static_cast<int>(vecEmitters_.size()) < StageLightRender::MAX_EMITTERS)
					vecEmitters_.push_back(stPlan.stEmitter_);

				if (stPlan.bIsSpark_ && fSecond <= fStart + stPlan.stEmitter_.duration)
					fSparkGlow = 1.0f;
			}

			stStageRender_.SetEmitters(vecEmitters_);
			return fSparkGlow;
		}


		const nsData::LiveLightCue* LiveLightShow::FindCue(int iRig, float fSecond, const nsData::LiveLightCue*& pOutPrev) const
		{
			/* 時刻の順に並んでいるので、前から見て、始まっているもののうち最後のものが今のきっかけ。*/
			pOutPrev = nullptr;
			const nsData::LiveLightCue* pCurrent = nullptr;
			const std::string& sRigName = stStatus_.vecRigs_[iRig].sName_;
			for (const nsData::LiveLightCue& stCue : stStatus_.vecCues_)
			{
				if (stCue.fTime_ > fSecond)
					break;

				if (!IsCueForRig(stCue, sRigName))
					continue;

				/* 同じ時刻のものは上書き(1つ前にはしない。同じ時刻の全体向けから一部向けへ、切り替えの途中を見せないため)。*/
				if (pCurrent == nullptr || pCurrent->fTime_ != stCue.fTime_)
					pOutPrev = pCurrent;
				pCurrent = &stCue;
			}

			return pCurrent;
		}


		LiveLightShow::FixtureLook LiveLightShow::EvaluateCue(const Fixture& stFixture, const nsData::LiveLightCue& stCue, float fBeat) const
		{
			const nsData::LiveLightRig& stRig = stStatus_.vecRigs_[stFixture.iRig_];
			const int iCount = (std::max)(1, stFixture.iCount_);
			const int iIndex = stFixture.iIndex_;
			const float fSide = (iCount > 1) ? (static_cast<float>(iIndex) / static_cast<float>(iCount - 1)) * 2.0f - 1.0f : 0.0f;
			const float fOrder = static_cast<float>(iIndex) / static_cast<float>(iCount);
			const float fCycle = fBeat / fBeatsPerBar_ * stCue.fSpeed_;
			const float fPan = Math::DegToRad(fPanDegree_ * stRig.fSwing_);
			const float fTilt = Math::DegToRad(fTiltDegree_ * stRig.fSwing_);

			/* 向き。決めた向きから、動き方に合わせて左右(pan)と上下(tilt)に振る。*/
			float fPanAngle = 0.0f;
			float fTiltAngle = 0.0f;
			switch (stCue.enPattern_)
			{
			case nsData::EnLightPattern::Sweep:
				fPanAngle = fPan * sinf(fTwoPi_ * fCycle);
				break;

			case nsData::EnLightPattern::Fan:
				fPanAngle = fPan * fSide * (0.5f - 0.5f * cosf(fTwoPi_ * fCycle));
				fTiltAngle = fTilt * 0.3f * sinf(fTwoPi_ * fCycle);
				break;

			case nsData::EnLightPattern::Cross:
				fPanAngle = fPan * sinf(fTwoPi_ * fCycle) * ((iIndex % 2 == 0) ? 1.0f : -1.0f);
				break;

			case nsData::EnLightPattern::Wave:
				fPanAngle = fPan * sinf(fTwoPi_ * (fCycle - fOrder));
				fTiltAngle = fTilt * 0.5f * sinf(fTwoPi_ * (fCycle - fOrder) * 2.0f);
				break;

			case nsData::EnLightPattern::Circle:
				fPanAngle = fPan * 0.7f * sinf(fTwoPi_ * (fCycle + fOrder));
				fTiltAngle = fTilt * cosf(fTwoPi_ * (fCycle + fOrder));
				break;

			default:
				/* 止める・ストロボ・追いかけ・暗転は、決めた向きのまま。*/
				break;
			}

			FixtureLook stLook;
			stLook.vDirection_ = RotateDirection(stFixture.vBaseDirection_, fPanAngle, fTiltAngle);

			/* 色。拍ごとに色を送るときは、拍の数だけ隣へずらす。*/
			const int iColorShift = stCue.bColorChase_ ? static_cast<int>(fBeat) : 0;
			stLook.vColor_ = PickColor(stCue.vecColors_, iIndex + iColorShift);

			/* 明るさ。*/
			float fIntensity = stCue.fIntensity_ * stRig.fIntensity_;
			switch (stCue.enPattern_)
			{
			case nsData::EnLightPattern::Blackout:
				fIntensity = 0.0f;
				break;

			case nsData::EnLightPattern::Strobe:
				/* 半拍ごとに、頭の短い間だけ強く光る。*/
				fIntensity *= (Fraction(fBeat * 2.0f) < fStrobeOnRate_) ? fStrobeIntensity_ : 0.0f;
				break;

			case nsData::EnLightPattern::Chase:
			{
				/* 拍ごとに先頭が隣へ移り、すぐ後ろが少し残る。*/
				const int iLead = static_cast<int>(fBeat) % iCount;
				const int iBehind = (iLead - iIndex + iCount) % iCount;
				fIntensity *= (iBehind == 0) ? fChaseLeadIntensity_ : ((iBehind == 1) ? fChaseTailIntensity_ : fChaseRestIntensity_);
				break;
			}

			default:
				break;
			}

			/* 拍の頭でパッと明るくし、次の拍までに落とす。*/
			if (stCue.bBeatFlash_)
				fIntensity *= fBeatFlashBase_ + fBeatFlashPeak_ * expf(-Fraction(fBeat) * fBeatFlashDecay_);

			stLook.fIntensity_ = fIntensity;
			return stLook;
		}


		void LiveLightShow::UpdateKeyLights(const nsData::LiveLightCue* pCue, float fBeat, float fSparkGlow, float fSecond)
		{
			/* 今の色の並びと明るさ。きっかけがまだ無ければ白で静かに照らす。*/
			static const std::vector<float> vecWhite = { 1.0f, 1.0f, 1.0f };
			const std::vector<float>& vecColors = (pCue != nullptr && !pCue->vecColors_.empty()) ? pCue->vecColors_ : vecWhite;
			float fIntensity = (pCue != nullptr) ? pCue->fIntensity_ : 0.6f;
			const bool bIsBlackout = (pCue != nullptr) && pCue->enPattern_ == nsData::EnLightPattern::Blackout;

			/*
			 * 環境光。きっかけに ambient が書かれていれば、その値へ fade の秒数で近づける(シルエットにする締めなど)。
			 * 書かれていなければ keyLight.ambient。変わったときだけシーンの光を書き換える。
			 */
			{
				const float fTarget = (pCue != nullptr && pCue->fAmbient_ >= 0.0f) ? pCue->fAmbient_ : stStatus_.fAmbient_;
				if (fCurrentAmbient_ < 0.0f)
					fCurrentAmbient_ = stStatus_.fAmbient_;
				const float fFade = (pCue != nullptr) ? (std::max)(0.05f, pCue->fFade_) : 0.05f;
				const float fNext = fCurrentAmbient_ + (fTarget - fCurrentAmbient_) * (std::min)(1.0f, fLastDeltaTime_ / fFade);
				if (fabsf(fNext - fCurrentAmbient_) > 1.0e-4f)
				{
					fCurrentAmbient_ = fNext;
					Vector3 vLightDirection(0.0f, -1.0f, 1.0f);
					vLightDirection.Normalize();
					g_renderingEngine->SetDirectionalLight(vLightDirection, Vector3(fNext, fNext, fNext));
					g_renderingEngine->SetAmbientLight(Vector3(fNext, fNext, fNext * 1.2f));
					g_renderingEngine->SetHemLight(Vector3::Zero, Vector3(fNext * 0.3f, fNext * 0.3f, fNext * 0.6f), Vector3::AxisY);
				}
			}

			/* 縁の光ともやも、きっかけの値へ同じように近づける。*/
			UpdateAirLook(pCue);

			if (pCue != nullptr && pCue->bBeatFlash_)
				fIntensity *= fBeatFlashBase_ + fBeatFlashPeak_ * expf(-Fraction(fBeat) * fBeatFlashDecay_);
			fIntensity *= fDim_;

			/* LED ウォールは今の色の並びの1つめと2つめ。*/
			StageLightRender::Settings& stSettings = stStageRender_.GetSettings();
			const Vector3 vWallA = PickColor(vecColors, 0) * fWallColorRate_;
			const Vector3 vWallB = PickColor(vecColors, 1) * fWallColorRate_;
			stSettings.wallColorA = { vWallA.x, vWallA.y, vWallA.z, 1.0f };
			stSettings.wallColorB = { vWallB.x, vWallB.y, vWallB.z, 1.0f };
			stSettings.wallIntensity = bIsBlackout ? 0.0f : stStatus_.fWallIntensity_ * (std::min)(1.0f, fIntensity);

			/* フォロースポット・ビームに合わせたスポット・足元の光は、keyLight の enabled と別に切り替える。*/
			/* フォロースポットは、きっかけに followSpot(倍率)が書かれていればそれを掛ける(0 で消す。シルエットの締めなど)。*/
			fFollowSpotRate_ = (pCue != nullptr && pCue->fFollowSpot_ >= 0.0f) ? pCue->fFollowSpot_ : 1.0f;
			UpdateSpotLights(bIsBlackout);
			UpdateFootLights(vecColors, fIntensity, bIsBlackout, fBeat, fSparkGlow, fSecond);

			if (!stStatus_.bIsKeyLightEnabled_)
				return;

			/* 踊り手の真ん中あたり。*/
			const float fKey = stStatus_.fKeyIntensity_;
			const Vector3 vCenter(fCenterX_, fStageHeight_ * 0.4f, fFrontZ_ + fDepth_ * 0.35f);

			/*
			 * 光の置き場所から並びの中心へ向け、並びの端まで入る広がりと、遠くても弱まりすぎない届く距離にする。
			 * 人数が多いと並びが広く、光も遠くなるので、固定の値だと端の人が暗くなる。
			 */
			const float fHalfWidth = fHalfWidth_;
			auto SetKeyLight = [&vCenter, fHalfWidth](int iSlot, const Vector3& vPosition, const Vector3& vColor)
				{
					const Vector3 vToCenter = vCenter - vPosition;
					const float fDistance = (std::max)(1.0f, vToCenter.Length());
					const float fAngle = (std::max)(fKeyMinAngle_, atanf(fHalfWidth / fDistance) * fKeyAngleMargin_);
					g_renderingEngine->SetSpotLight(iSlot, vPosition, vColor, fDistance * fKeyRangeRate_, vToCenter, fAngle);
				};

			/* 正面: 顔が見えるよう、白い光をいつも少し当てておく(暗転中は弱める)。*/
			const Vector3 vFrontPosition(fCenterX_, fStageHeight_ * 1.6f, fFrontZ_ - fDepth_ - 30.0f);
			const float fFront = fKey * fKeyFrontRate_ * (bIsBlackout ? fKeyBlackoutRate_ : 1.0f) * fDim_;
			SetKeyLight(iKeyFrontSlot_, vFrontPosition, vKeyFrontColor_ * fFront);

			/* 左右と後ろ: 今の色で当てる。暗転中は消す。*/
			const float fColor = bIsBlackout ? 0.0f : fKey * fIntensity;
			const Vector3 vLeftPosition(fCenterX_ - fHalfWidth_ - 30.0f, fStageHeight_ * 1.2f, fFrontZ_ + fDepth_ * 0.3f);
			const Vector3 vRightPosition(fCenterX_ + fHalfWidth_ + 30.0f, fStageHeight_ * 1.2f, fFrontZ_ + fDepth_ * 0.3f);
			const Vector3 vBackPosition(fCenterX_, fStageHeight_ * 2.2f, fFrontZ_ + fDepth_ + 20.0f);
			SetKeyLight(iKeyLeftSlot_, vLeftPosition, PickColor(vecColors, 0) * fColor);
			SetKeyLight(iKeyRightSlot_, vRightPosition, PickColor(vecColors, 1) * fColor);
			SetKeyLight(iKeyBackSlot_, vBackPosition, PickColor(vecColors, 2) * fColor);
		}


		void LiveLightShow::UpdateAirLook(const nsData::LiveLightCue* pCue)
		{
			/* きっかけに書かれていない項目は、既定(縁は白・強さ1・鋭さ5、もやは haze の設定)へ戻す。*/
			AirLook stTarget;
			stTarget.vHazeColor_ = Vector3(stStatus_.afHazeColor_[0], stStatus_.afHazeColor_[1], stStatus_.afHazeColor_[2]);
			stTarget.fHaze_ = stStatus_.fHazeAmount_;
			if (pCue != nullptr)
			{
				if (pCue->fRim_ >= 0.0f)
					stTarget.fRim_ = pCue->fRim_;
				if (pCue->fRimPower_ > 0.0f)
					stTarget.fRimPower_ = pCue->fRimPower_;
				if (pCue->vecRimColor_.size() >= 3)
					stTarget.vRimColor_ = PickColor(pCue->vecRimColor_, 0);
				if (pCue->fHaze_ >= 0.0f)
					stTarget.fHaze_ = pCue->fHaze_;
				if (pCue->vecHazeColor_.size() >= 3)
					stTarget.vHazeColor_ = PickColor(pCue->vecHazeColor_, 0);
			}

			/* 最初は、きっかけの値にすぐ合わせる。*/
			if (!bIsAirLookReady_)
			{
				stAirLook_ = stTarget;
				bIsAirLookReady_ = true;
				return;
			}

			/* 環境光と同じく、fade の秒数で近づける。*/
			const float fFade = (pCue != nullptr) ? (std::max)(0.05f, pCue->fFade_) : 0.05f;
			const float fRate = (std::min)(1.0f, fLastDeltaTime_ / fFade);
			stAirLook_.vRimColor_.Lerp(fRate, stAirLook_.vRimColor_, stTarget.vRimColor_);
			stAirLook_.fRim_ += (stTarget.fRim_ - stAirLook_.fRim_) * fRate;
			stAirLook_.fRimPower_ += (stTarget.fRimPower_ - stAirLook_.fRimPower_) * fRate;
			stAirLook_.vHazeColor_.Lerp(fRate, stAirLook_.vHazeColor_, stTarget.vHazeColor_);
			stAirLook_.fHaze_ += (stTarget.fHaze_ - stAirLook_.fHaze_) * fRate;
		}


		void LiveLightShow::UpdateSpotLights(bool bIsBlackout)
		{
			/*
			 * フォロースポット: 前の高い所から、センターの人の胸のあたりへ細く当てる。
			 * 暗転中も消さず、少し強くする(暗い中でセンターだけを浮かせる)。
			 */
			const nsData::LiveLightStatus& s = stStatus_;
			const Vector3 vFollowColor(s.afFollowSpotColor_[0], s.afFollowSpotColor_[1], s.afFollowSpotColor_[2]);
			const float fFollow = s.fFollowSpotIntensity_ * (bIsBlackout ? fFollowBlackoutRate_ : 1.0f) * fFollowSpotRate_;
			const float fRadius = fStageHeight_ * fFollowRadiusRate_;
			for (int i = 0; i < iFollowSlotCount_; i++)
			{
				const int iSlot = iFollowSlotBegin_ + i;
				if (i >= s.iFollowSpotCount_ || i >= static_cast<int>(vecLeadPositions_.size()))
				{
					g_renderingEngine->SetSpotLight(iSlot, Vector3::Zero, Vector3::Zero, 0.0f, Vector3(0.0f, -1.0f, 0.0f), 0.0f);
					continue;
				}

				/* 灯体は前の高い所に、追う人の横の位置へ少し寄せて置く(真正面からの平たい光にしない)。*/
				const Vector3& vTarget = vecLeadPositions_[i];
				const Vector3 vPosition(fCenterX_ + (vTarget.x - fCenterX_) * 0.5f, fStageHeight_ * fFollowHeightRate_, fFrontZ_ - fFollowBackDistance_);
				const Vector3 vToTarget = vTarget - vPosition;
				const float fDistance = (std::max)(1.0f, vToTarget.Length());
				g_renderingEngine->SetSpotLight(iSlot, vPosition, vFollowColor * fFollow, fDistance * fFollowRangeRate_, vToTarget, atanf(fRadius / fDistance));
			}

			/* ビームに合わせたスポット: 灯体のビームと同じ位置・向き・色で、少し広めに当てる。暗転中は消す。*/
			for (int i = 0; i < 2; i++)
			{
				const int iFixture = aiBeamSpotFixture_[i];
				const bool bIsValid = s.bIsBeamSpotEnabled_ && !bIsBlackout && iFixture >= 0 && iFixture < static_cast<int>(vecBeams_.size());
				if (!bIsValid)
				{
					g_renderingEngine->SetSpotLight(aiBeamSpotSlot_[i], Vector3::Zero, Vector3::Zero, 0.0f, Vector3(0.0f, -1.0f, 0.0f), 0.0f);
					continue;
				}

				const StageLightRender::Beam& stBeam = vecBeams_[iFixture];
				const Vector3 vColor = Vector3(stBeam.color.x, stBeam.color.y, stBeam.color.z) * (stBeam.color.w / fBeamBrightness_ * s.fBeamSpotIntensity_);
				const float fAngle = (std::max)(fBeamSpotMinAngle_, atanf(stBeam.tanHalfAngle) * fBeamSpotAngleRate_);
				g_renderingEngine->SetSpotLight(aiBeamSpotSlot_[i], Vector3(stBeam.origin.x, stBeam.origin.y, stBeam.origin.z), vColor, stBeam.length,
					Vector3(stBeam.direction.x, stBeam.direction.y, stBeam.direction.z), fAngle);
			}

			/* 懐中電灯の番号は使わない。*/
			g_renderingEngine->SetSpotLight(iUnusedSpotSlot_, Vector3::Zero, Vector3::Zero, 0.0f, Vector3(0.0f, -1.0f, 0.0f), 0.0f);
		}


		void LiveLightShow::UpdateFootLights(const std::vector<float>& vecColors, float fIntensity, bool bIsBlackout, float fBeat, float fSparkGlow, float fSecond)
		{
			/* 床の前の縁に横へ等間隔に並べ、今の色を拍ごとに隣へ送る。火花が出ている間は橙を足して揺らす。*/
			const nsData::LiveLightStatus& s = stStatus_;
			const float fHalfRowWidth = fHalfWidth_ + s.fFloorMargin_ * 0.3f;
			const float fSpacing = fHalfRowWidth * 2.0f / static_cast<float>(iSceneLightCount_);
			const float fRange = (std::max)(fSpacing * fFootRangeRate_, fStageHeight_ * fFootMinRangeRate_);
			const float fZ = fFrontZ_ - s.fFrontMargin_ * 0.5f;
			const int iShift = static_cast<int>(fBeat);
			for (int i = 0; i < iSceneLightCount_; i++)
			{
				Vector3 vColor = Vector3::Zero;
				if (s.bIsFootLightEnabled_)
				{
					if (!bIsBlackout)
						vColor = PickColor(vecColors, i + iShift) * (s.fFootLightIntensity_ * fIntensity);

					if (fSparkGlow > 0.0f)
					{
						const float fFlicker = 0.75f + 0.25f * sinf(fSecond * 37.0f + static_cast<float>(i) * 1.7f);
						vColor += vSparkGlowColor_ * (s.fFootLightIntensity_ * fSparkGlow * fFlicker);
					}
				}

				const Vector3 vPosition(fCenterX_ - fHalfRowWidth + fSpacing * (static_cast<float>(i) + 0.5f), fFootLightY_, fZ);
				g_renderingEngine->SetPointLight(i, vPosition, vColor, (vColor.LengthSq() > 0.0f) ? fRange : 0.0f);
			}
		}


		Vector3 LiveLightShow::ToWorld(const float afRelative[3]) const
		{
			/* x は横幅の半分を1、z は前の列を0・後ろの列を1 とした割合。y はそのまま高さ。*/
			return Vector3(fCenterX_ + afRelative[0] * fHalfWidth_, afRelative[1], fFrontZ_ + afRelative[2] * fDepth_);
		}
	}
}
