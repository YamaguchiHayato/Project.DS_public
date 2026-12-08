#pragma once
#include <atomic>
#include <thread>

/**
 * @file   TitleStage.h
 * @brief  メニュー画面に立たせるモデルと、そのためのカメラを用意する。
 * @author Izumida Kiryu
 * @date   2026/10/29
 * @date   2026/12/08: ファイルの読み込みを裏スレッドにまわす。
 * @note   メニューの文字などの2D表示は TitleUI が受け持つ。こちらは3D表示だけを受け持つ。
 *         モデルは PMX。tkm の ModelRender と違い、描画はエンジンの PMX 専用パスが行うので、
 *         このクラスの Render では描かない。出し入れは描画エンジンへの登録と解除で行う。
 *         カメラはシーンをまたいで共用なので、来たときの値を控えて、抜けるときに戻す。
 *         ライトは触らない。PMX は SceneLight を見ず、自前のシェーディングで描くため。
 *         手に持たせる拳銃は tkm なので、こちらは通常の ModelRender として Render で描く。
 *         置き場所は、描画エンジンが求めた右手のボーンの位置から毎フレーム組み立てる。
 *         左手は、モーションの姿勢を PMXPose へ写したうえで、銃を包む場所へ IK で寄せる。
 *         モーションは別の体型のモデルで作られているので、そのままだと左手が銃から外れるため。
 */

namespace nsApp
{
	namespace nsUI
	{
		class TitleStage : public IGameObject
		{
		public:
			/* コンストラクタとデストラクタ。*/
			TitleStage() = default;
			virtual ~TitleStage();


		public:
			/* ライフサイクル。*/
			/**
			 * @brief 初期化処理。
			 * @return 初期化に成功したらtrue。
			 */
			bool Start() override;

			/**
			 * @brief 更新処理。
			 */
			void Update() override;

			/**
			 * @brief 描画処理。
			 * @param rc レンダリングコンテキスト。
			 * @details PMX はエンジンの専用パスが描くので、ここでは手に持たせた銃だけを描く。
			 */
			void Render(RenderContext& rc) override;


		public:
			/**
			 * @brief モデルを見せるかどうかを切り替える。
			 * @param bIsVisible 見せるなら true。
			 * @details 読み込みの前に呼ばれてもよい。実際の出し入れは Update で合わせる。
			 */
			void SetVisible(bool bIsVisible);

			/**
			 * @brief モデルを読み込めたかどうかを返す。
			 * @return 読み込めていたら true。
			 */
			inline bool IsLoaded() const
			{
				/* 読み込みの結果を返す。*/
				return bIsLoaded_;
			}

			/**
			 * @brief メニュー用にモデルが見えているか（登録済み）を返す。
			 * @return 見えていれば true。
			 */
			inline bool IsShowing() const
			{
				return bIsVisible_ && bIsRegistered_ && bIsPoseFrozen_;
			}


		private:
			/**
			 * @brief モデルが画面の右側に来るようにカメラを置く。
			 */
			void SetUpCamera();

			/**
			 * @brief 描画エンジンへの登録と解除を、見せるかどうかに合わせる。
			 * @param bIsRegister 登録するなら true。
			 */
			void RegisterModel(bool bIsRegister);

			/**
			 * @brief 待機モーションを実時間で進める。
			 */
			void UpdateMotion();

			/**
			 * @brief 手に持たせる拳銃を読み込む。
			 * @details モデルと大きさ・握る場所は weapon.json のハンドガンの値を使う。
			 */
			void LoadGun();

			/**
			 * @brief モーションの姿勢を PMXPose へ写し、左手を銃へ IK で寄せて、描画に使わせる。
			 * @details モーションは1フレームだけの静止ポーズなので、読み込み時に一度だけ解く。
			 *          右腕は触らないので、銃の置き場所(右手基準)は変わらない。
			 */
			void BuildSupportHandPose();

			/**
			 * @brief 最初に描くフレームから構えの姿勢で出せるよう、姿勢を一度だけ求めておく。
			 * @details 描画エンジンは物理を落ち着かせている間、姿勢を求めずに描く。
			 *          何もしないと、出した直後の数フレームが素体の T ポーズになる。
			 */
			void PrepareFirstPose();

			/**
			 * @brief 拳銃を右手の中へ置く。
			 * @details 向きは前腕(ひじ→手首)の向き、握る場所は手首と中指の付け根の間に合わせる。
			 *          ボーンの位置がまだ取れなければ置かず、描かない。
			 */
			void PlaceGun();

			/**
			 * @brief PMXの読み込みを開始する（テクスチャは Update で進める）。
			 * @return 開始できたら true。
			 */
			bool BeginLoadModel();

			/**
			 * @brief テクスチャ読み込み後に VMD・銃・姿勢を仕上げる。
			 * @return 仕上げられたら true。
			 */
			bool FinishLoadModel();


		private:
			PMXLoader stPmxLoader_;			//! PMXの読み込み。
			PMXModel stPmxModel_;			//! 読み込んだモデル。
			PMXRender stPmxRender_;			//! モデルの描画。
			VMDLoader stVmdLoader_;			//! 待機モーション。
			ModelRender stGunModel_;		//! 手に持たせる拳銃。
			PMXPose stPose_;				//! モーションの姿勢に、左手の IK を足したもの。描画はこの姿勢で行う。

			Vector3 vGunRawCenter_ = Vector3::Zero;	//! 拳銃の外接箱の中心(読み込んだままの座標)。原点のズレを打ち消すのに使う。
			Vector3 vGunGrip_ = Vector3::Zero;		//! 拳銃を握る場所(外接箱の中心からの 右・上・前。MMDの単位)。
			float fGunScale_ = 1.0f;				//! 拳銃をMMDの単位の実寸へ合わせる倍率。
			int iRightElbowBone_ = -1;				//! 右ひじのボーン。
			int iRightWristBone_ = -1;				//! 右手首のボーン。
			int iRightMiddleBone_ = -1;				//! 右中指の付け根のボーン。
			bool bIsGunLoaded_ = false;				//! 拳銃を読み込めたか。
			bool bIsGunPlaced_ = false;				//! このフレーム拳銃を手に置けたか。置けていなければ描かない。

			/*
			 * モーションは固定のdtを積むのではなく、立たせてからの実経過秒で進める。
			 * 積み上げだとフレーム落ちのたびに再生の速さがぶれて、カクついて見えるため。
			 */
			Stopwatch stMotionClock_;		//! モーションを進めるための時計。
			float fMotionEndSecond_ = 0.0f;	//! モーションの終わり(秒)。0より大きければこの周期で繰り返す。
			float fPrevMotionSecond_ = 0.0f;//! 前フレームのモーションの時刻(秒)。繰り返しの折り返しを見つけるのに使う。

			Vector3 vSavedCameraPosition_ = Vector3::Zero;	//! 来たときのカメラ位置。
			Vector3 vSavedCameraTarget_ = Vector3::Zero;	//! 来たときのカメラ注視点。
			float fSavedViewAngle_ = 0.0f;	//! 来たときの画角(ラジアン)。
			float fSavedNear_ = 0.0f;		//! 来たときのカメラの手前の面。
			float fSavedFar_ = 0.0f;		//! 来たときのカメラの奥の面。
			float fModelHeight_ = 0.0f;		//! 頂点から測ったモデルの背丈。カメラの寄り引きの基準にする。
			bool bIsLoaded_ = false;		//! モデルを読み込めたか。
			bool bIsRegistered_ = false;	//! 描画エンジンに登録しているか。
			bool bIsVisible_ = false;		//! モデルを見せるか。
			bool bIsLoadingTextures_ = false;	//! UpdateLoader 継続中か。
			bool bPendingBeginLoad_ = false;	//! Start の直後は読まず、次フレームから始める。
			bool bIsCameraApplied_ = false;		//! メニュー用カメラを置いたか。

			std::thread stLoadThread_;
			std::atomic<bool> bIsDiskLoaded_ = false;
			bool bIsDiskValid_ = false;
			bool bIsWaitingDisk_ = false;
			bool bIsRenderInited_ = false;
			bool bPendingLoadGun_ = false;	//! 銃は次フレームで読む。
			bool bRequestVisible_ = false;	//! 表示希望。ロード完了後に bIsVisible_ へ反映する。
			bool bIsPoseFrozen_ = false;	//! メニュー用に姿勢を固定したか。
		};
	}
}
