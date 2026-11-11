#pragma once

#include "Weapon.h"
#include "Src/Data/ViewModelTable.h"

namespace nsApp
{
	namespace nsActor
	{
		class Player;

		/**
		 * @file   PlayerViewModel.h
		 * @brief  一人称で見える腕(MMDモデル)と、その手に持たせる銃の置き場所。
		 * @author Izumida Kiryu
		 * @date   2026/11/09
		 * @details 1フレームの流れ:
		 *          1. 持ち方の VPD(配布の射撃ポーズ)を当てて、体・腕・指の形を決める(覗き込みの度合いで2つを混ぜる)
		 *          2. 銃をカメラの前の決まった場所(腰だめ / 覗き込み)に置き、リロード・走り・反動・揺れで動かす
		 *          3. 右手を銃のグリップへ、左手をハンドガード(拳銃は右手の上)へ、2本の骨の IK で吸着させる。
		 *             手首の向きは「VPD で銃を正面へ構えたときの向き」を銃と一緒に回したもの。肘を張る向きも VPD のまま
		 *          銃が揺れても、覗き込んでも、リロードで傾いても、手は VPD の握り方のまま銃から離れない。
		 * @note   計算は Tools/fbx2pmx/gunpose.py と同じ(画像で確かめながら数値を詰められる)。式を変えるときは両方を直す。
		 *         座標の約束:
		 *         ・カメラ空間はゲーム単位(cm)で 右 +X・上 +Y・前 +Z。銃の空間も同じ向き(銃口 +Z、原点は外接箱の中心)
		 *         ・モデル空間は PMX のまま(MMD の単位・正面 -Z)。VPD を当てた目をカメラに合わせ、Y 軸まわりに 180 度回す
		 *         カメラは g_camera3D から読む(シーンが今のフレームに置いたカメラ)。腕と銃が画面に貼り付き、1フレームずれない。
		 *         PlayerView(三人称の体・手の銃)とは別に持つ。一人称のときだけ描画エンジンへ登録する。
		 */
		class PlayerViewModel
		{
		public:
			/* コンストラクタとデストラクタ。*/
			PlayerViewModel() = default;
			virtual ~PlayerViewModel();


		public:
			/**
			 * @brief 所有者を結びつける。
			 * @param pPlayer 操作キャラ(非所有)。
			 */
			inline void Bind(Player* pPlayer)
			{
				pPlayer_ = pPlayer;
			}

			/**
			 * @brief 腕のモデルと、持ち方ごとの VPD を読み込む。
			 * @return 腕を出せるようになったら true。モデルが無ければ false(今まで通り銃だけを画面に出す)。
			 */
			bool Init();

			/**
			 * @brief 読み込めているか。
			 */
			inline bool IsLoaded() const
			{
				return bIsLoaded_;
			}

			/**
			 * @brief 腕を描くかどうかを切り替える(描画エンジンへの登録と解除)。
			 * @param bIsVisible 描くなら true。
			 */
			void SetVisible(bool bIsVisible);

			/**
			 * @brief 今のフレームの銃の置き場所と腕の姿勢を求める。
			 * @param pWeapon 持っている武器。
			 * @details 結果は GetGunCount / GetGunPosition / GetGunRotation で取り出す。
			 */
			void Update(nsWeapon::Weapon* pWeapon);

			/**
			 * @brief 置く銃の数(二丁持ちなら2)。
			 */
			inline int GetGunCount() const
			{
				return iGunCount_;
			}

			/**
			 * @brief 銃の中心(外接箱の中心)のワールド座標。
			 * @param iIndex 0 が右手、1 が二丁持ちの左手。
			 */
			inline const Vector3& GetGunPosition(int iIndex) const
			{
				return avGunPosition_[iIndex];
			}

			/**
			 * @brief 銃のワールドでの向き(銃の空間 → ワールド)。
			 * @param iIndex 0 が右手、1 が二丁持ちの左手。
			 */
			inline const Quaternion& GetGunRotation(int iIndex) const
			{
				return aqGunRotation_[iIndex];
			}

			/**
			 * @brief 画面に出している銃の銃口のワールド座標を求める。
			 * @param iIndex 0 が右手、1 が二丁持ちの左手。
			 * @param vOutPosition 銃口の位置。求められたときだけ書き換える。
			 * @return 求められたら true。腕を出していない(三人称・腕を読めていない)ときと、その銃を置いていないときは false。
			 * @details 銃口は Update でカメラ空間に控えておき、呼ばれた時のカメラでワールドへ直す。
			 *          撃つ処理は腕の Update より先に走るので、こうしないと視点を振ったぶん銃口から外れる。
			 */
			bool GetMuzzlePosition(int iIndex, Vector3& vOutPosition) const;


		private:
			/**
			 * @brief 片腕のボーン番号と、基準姿勢での手の形。
			 */
			struct ArmBones
			{
				int iUpper_ = -1;		//! 腕。
				int iLower_ = -1;		//! ひじ。
				int iTwist_ = -1;		//! 手捩(無ければ -1)。
				int iWrist_ = -1;		//! 手首。
				DirectX::XMFLOAT3 vPalmNormal_ = { 0.0f, 0.0f, 0.0f };	//! 基準姿勢での手のひらの向き。
				DirectX::XMFLOAT3 vKnuckles_ = { 0.0f, 0.0f, 0.0f };	//! 基準姿勢での指の付け根の真ん中。
				DirectX::XMFLOAT3 vWristRest_ = { 0.0f, 0.0f, 0.0f };	//! 基準姿勢での手首の位置。
				DirectX::XMFLOAT3 vForearmAxis_ = { 0.0f, 0.0f, 0.0f };	//! 基準姿勢での前腕の向き(手捩のひねりの軸)。
				bool bIsValid_ = false;	//! 必要なボーンが揃っているか。
			};

			/**
			 * @brief 片腕のボーン番号と、基準姿勢での手の形を調べる。
			 * @param pSide "右" か "左"(UTF-8)。
			 * @param stOutArm 受け取り先。
			 */
			void FindArmBones(const char* pSide, ArmBones& stOutArm);

			/**
			 * @brief カメラ空間での銃の置き場所を組み立てる(腰だめ/覗き込み → リロード → 走り・持ち替え → 反動・突き飛ばし → 揺れ)。
			 * @param stHold   持ち方。
			 * @param stView   銃ごとの持つ場所。
			 * @param fSide    右手の銃なら +1、二丁持ちの左手の銃なら -1。
			 * @param vOutPosition 銃の中心の位置。
			 * @param qOutRotation 銃の向き。
			 */
			void BuildGunPlacement(const nsData::ViewHoldStatus& stHold, const nsWeapon::WeaponViewHold& stView, float fSide, DirectX::XMVECTOR& vOutPosition, DirectX::XMVECTOR& qOutRotation) const;

			/**
			 * @brief 手の基準点(指の付け根の真ん中から手のひら側へ fDepth(cm))を vAnchor に置く手首の位置。
			 */
			DirectX::XMVECTOR CalcWristTarget(const ArmBones& stArm, DirectX::FXMVECTOR vAnchor, DirectX::FXMVECTOR qHand, float fDepth) const;

			/**
			 * @brief VPD を当てた姿勢での、肩→手首の線から見たひじの向き。
			 */
			DirectX::XMVECTOR CalcPole(const ArmBones& stArm) const;

			/**
			 * @brief 腕・ひじを2本の骨の IK で解き、手首の向きを qHand(モデル空間)にする。
			 * @details 前腕の軸まわりのひねりは手捩へ入れ、手捩1〜3 が前腕へ配る(手首だけがねじれないように)。
			 */
			void SolveArm(const ArmBones& stArm, DirectX::FXMVECTOR vWristTarget, DirectX::FXMVECTOR qHand, DirectX::FXMVECTOR vPole);

			/**
			 * @brief 二丁持ちの左手の指を、右手の指の握りを左右反転したものにする。
			 */
			void MirrorRightFingersToLeft();

			/**
			 * @brief カメラ空間 → モデル空間。
			 */
			DirectX::XMVECTOR ToModel(DirectX::FXMVECTOR vCamera) const;

			/**
			 * @brief 腕のモデルを、カメラに合わせて置く。
			 */
			void PlaceModel();


		private:
			Player* pPlayer_ = nullptr;					//! 所有者(非所有)。
			PMXLoader stPmxLoader_;						//! PMX の読み込み。
			PMXModel stPmxModel_;						//! 腕のモデル。
			PMXRender stPmxRender_;						//! 腕の描画。
			PMXPose stPose_;							//! 今のフレームの腕の姿勢。
			VPDLoader astHipPose_[static_cast<int>(nsWeapon::EnViewHold::Num)];	//! 持ち方ごとの腰だめの VPD。
			VPDLoader astAdsPose_[static_cast<int>(nsWeapon::EnViewHold::Num)];	//! 持ち方ごとの覗き込みの VPD(無ければ読まない)。
			ArmBones astArm_[2];						//! 0 が右腕、1 が左腕。
			int aiEye_[2] = { -1, -1 };					//! 右目・左目のボーン(目の位置をカメラに合わせる)。
			int iHead_ = -1;							//! 頭のボーン(目が無いモデル用)。
			std::vector<std::pair<int, int>> vecFingerPair_;	//! 左右の指のボーンの組(右, 左)。二丁持ちで右の握りを左へ写す。
			float fModelScale_ = 1.0f;					//! MMD の単位 → ゲームの単位。

			/* このフレームの計算結果。*/
			DirectX::XMFLOAT3 vEye_ = { 0.0f, 0.0f, 0.0f };			//! VPD を当てた目の位置(モデル空間)。
			DirectX::XMFLOAT3 vEyeOffset_ = { 0.0f, 0.0f, 0.0f };	//! 目をカメラからずらす量(カメラ空間)。
			Vector3 vCameraPosition_ = Vector3::Zero;				//! カメラの位置。
			Quaternion qCamera_ = Quaternion::Identity;				//! カメラの向き(カメラ空間 → ワールド)。
			Vector3 avGunPosition_[2];								//! 銃の中心のワールド座標。
			Quaternion aqGunRotation_[2];							//! 銃のワールドでの向き。
			int iGunCount_ = 1;										//! 置く銃の数。
			DirectX::XMFLOAT3 avMuzzleCamera_[2] = {};				//! 銃口の位置(カメラ空間)。撃つときにその時のカメラでワールドへ直す。
			bool bHasMuzzle_ = false;								//! 銃口を求めてあるか。腕を出していない間は false。

			bool bIsLoaded_ = false;		//! 読み込めたか。
			bool bIsRegistered_ = false;	//! 描画エンジンに登録しているか。
		};
	}
}
