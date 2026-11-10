#pragma once
#include <string>
#include "Weapon.h"

namespace nsApp
{
	namespace nsData
	{
		/**
		 * @enum  EnViewLeftHand
		 * @brief 持ち方ごとの、左手の置き場所の決め方。
		 */
		enum class EnViewLeftHand : uint8_t
		{
			Gun,	//! 銃の上の場所(weapon.json の viewGripLeft)へ置く。長物のハンドガードなど。
			Pose,	//! VPD の右手との位置関係のまま置く。拳銃を両手で包む握りなど。
			Num,	//! 置き方の数。
		};

		/**
		 * @struct ViewHoldStatus
		 * @brief  一人称の腕での持ち方1つぶん(player.json の viewModel.holds.<名前>)。
		 *         位置はカメラ空間(右・上・前、cm)。角度は度(見た目の調整なので度にしている)。
		 */
		struct ViewHoldStatus
		{
			/* 当てる VPD。*/
			std::string sPosePath_;			//! 腰だめの VPD。
			std::string sAdsPosePath_;		//! 覗き込みの VPD。空なら sPosePath_ と同じ。

			/* 腰だめの構え。*/
			Vector3 vHipGrip_ = Vector3(12.0f, -17.0f, 26.0f);		//! 右手のグリップを置く場所。
			Vector3 vHipAngle_ = Vector3(2.0f, -4.0f, 6.0f);		//! 銃の傾き [銃口を上, 右, 右へ倒す](度)。
			Vector3 vEyeOffset_ = Vector3(0.0f, -3.0f, 20.0f);		//! VPD のモデルの目をカメラからずらす量(腰だめ)。腕ごと前へ出すと銃が小さく見える。
			Vector3 vAdsEyeOffset_ = Vector3(0.0f, 0.0f, 0.0f);	//! 同(覗き込み)。0 なら VPD どおり頬付けの位置。

			/* リロードの動きの抑え。*/
			float fReloadOffsetRate_ = 0.4f;	//! リロードで銃を動かす距離の倍率(player.json の reload に掛ける)。
			float fReloadAngleRate_ = 0.7f;		//! リロードで銃を傾ける角度の倍率。

			/* 手の収まり。*/
			float fRightGripDepth_ = 2.0f;	//! 右手の指の付け根から、握る芯までの深さ(cm)。
			float fLeftGripDepth_ = 2.5f;	//! 左手の指の付け根から、支える芯までの深さ(cm)。
			EnViewLeftHand enLeftHand_ = EnViewLeftHand::Gun;	//! 左手の置き場所の決め方。
			bool bIsTwoHanded_ = true;		//! 左手も銃に添えるか。
			bool bIsDual_ = false;			//! 二丁持ちか(左手にも同じ銃を持つ)。
		};

		/**
		 * @struct ViewModelStatus
		 * @brief  一人称で見える腕(MMDモデル)の設定(player.json の viewModel)。
		 */
		struct ViewModelStatus
		{
			std::string sModelPath_;		//! 腕のモデル(PMX)。
			float fScale_ = 0.0f;			//! モデルの倍率。0 なら基準姿勢の目の高さを eyeHeight に合わせて決める。
			float fDualSpread_ = 12.0f;		//! 二丁持ちで覗き込んだとき、左右の銃を中央からどれだけ離すか。
			float fLightBoost_ = 1.0f;		//! 腕の明るさの倍率。
			ViewHoldStatus aHolds_[static_cast<int>(nsWeapon::EnViewHold::Num)];	//! 持ち方ごとの設定。
		};

		/**
		 * @file   ViewModelTable.h
		 * @brief  一人称の腕の設定を Assets/data/player.json の "viewModel" から読む。
		 *         無い項目は既定値のまま(JSON が無くても起動できる)。
		 * @author Izumida Kiryu
		 * @date   2026/11/09
		 * @note   PlayerStatusTable と同じファイルを読むが、こちらは見た目(腕と構え)だけを受け持つ。
		 *         腕の値は Tools/fbx2pmx/gunpose.py が同じキーを読んで、ゲームと同じ計算の画像を作る。
		 */
		class ViewModelTable
		{
		public:
			/* コンストラクタとデストラクタ。*/
			ViewModelTable() = default;
			virtual ~ViewModelTable() = default;


		public:
			/**
			 * @brief 一人称の腕の設定を取得する。初回の呼び出しでJSONを読み込む。
			 * @return 一人称の腕の設定。
			 */
			static const ViewModelStatus& Get();

			/**
			 * @brief JSONを読み直す(既定値へ戻してから上書きし直す)。
			 */
			static void Load();
		};
	}
}
