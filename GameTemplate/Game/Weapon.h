#pragma once

namespace nsApp
{
	namespace nsWeapon
	{
		/**
		 * @enum EnWeaponType
		 * @brief 武器の種類。WeaponStatusテーブルの添字にもなる。
		 *        並びは本家(L4D2)のティア順(サブ→Tier1→Tier2)に寄せている。
		 */
		enum class EnWeaponType : uint8_t
		{
			Handgun,		//! ハンドガン(サブ。予備弾は無限)。
			Magnum,			//! マグナム(サブ。威力が高く貫通する)。
			SMG,			//! サブマシンガン(Tier1。連射は速いが1発は軽い)。
			PumpShotgun,	//! ポンプショットガン(Tier1。散弾。1発ずつ装填)。
			AssaultRifle,	//! アサルトライフル(Tier2)。
			AK47,			//! AK-47(Tier2。1発が重く反動が大きい)。
			CombatRifle,	//! コンバットライフル(Tier2。3点バースト)。
			HuntingRifle,	//! ハンティングライフル(Tier2。単発高威力。何体でも貫通)。
			DualHandgun,	//! 双魔銃《ヴァルプルギス》(メイン。右から左への2点バースト)。
			/*
			 * ↑ここに武器を追加したら、
			 * ・Assets/data/weapon.json に同じ名前で1件追加する。
			 * ・Src/Data/WeaponStatusTable.cpp のキー名一覧と既定値の表にも1件追加する。
			 */
			Num,			//! 武器の数。
		};

		/**
		 * @enum  EnWeaponSlot
		 * @brief 武器の区分。メインは予備弾数に限りがあり、サブは弾切れで詰まないよう無限にする。
		 *        WeaponInventory では「所持枠」の添字そのものになるので、並び順を変えない。
		 */
		enum class EnWeaponSlot : uint8_t
		{
			Main,	//! メイン武器(予備弾数に限りがある)。
			Sub,	//! サブ武器(予備弾数は無限。そのぶん火力は低い)。
			/*
			 * ↑ここに区分を追加したら、
			 * ・Src/Data/WeaponStatusTable.cpp のキー名一覧にも同じ順で1件追加する。
			 */
			Num,	//! 区分の数。所持枠の数にも使う。どの枠でもないことを表すのにも使う。
		};

		/**
		 * @enum  EnFireMode
		 * @brief 引き金の挙動。
		 */
		enum class EnFireMode : uint8_t
		{
			Semi,	//! 単発。押した瞬間に1発。
			Auto,	//! 連射。押している間、発射間隔ごとに撃つ。
			Burst,	//! 点射。押した瞬間に決まった発数を短い間隔で撃つ。
		};

		/**
		 * @enum  EnViewHold
		 * @brief 一人称の腕での銃の持ち方。player.json の viewModel.holds の名前と同じ並び。
		 *        持ち方ごとに、当てる VPD(射撃ポーズ)と腰だめの構えが決まる。
		 */
		enum class EnViewHold : uint8_t
		{
			Rifle,	//! 長物。右手でグリップ、左手でハンドガードを下から支える。
			Pistol,	//! 拳銃。両手で包んで握る。
			Smg,	//! 短機関銃。右手でグリップ、左手で前のマガジンを握る。
			Dual,	//! 二丁持ち。左右の手に1丁ずつ。
			/*
			 * ↑ここに持ち方を追加したら、
			 * ・Assets/data/player.json の viewModel.holds に同じ名前で1件追加する。
			 * ・Src/Data/WeaponStatusTable.cpp と Src/Data/ViewModelTable.cpp の名前の一覧にも追加する。
			 */
			Num,	//! 持ち方の数。
		};

		/**
		 * @struct WeaponViewHold
		 * @brief  一人称の腕で銃を持つ場所(weapon.json の view〜)。
		 *         位置は銃の中心(モデルの外接箱の中心)からの [右, 上, 前]。大きさは handLength にそろえた銃での cm。
		 *         腕の側の構え(VPD・腰だめの位置)は持ち方(enHold_)ごとに player.json で決める。
		 */
		struct WeaponViewHold
		{
			EnViewHold enHold_;			//! 持ち方。
			float afGripRight_[3];		//! 右手で握る場所(グリップの芯)。
			float afGripLeft_[3];		//! 左手で支える場所(ハンドガードの芯など)。
			float afSight_[3];			//! 覗き込んだとき画面の中心に来る点(照準の上)。
			float afMagazine_[3];		//! リロードで左手が取りに行く場所(マガジンの差込口)。
			float fAdsDistance_;		//! 覗き込んだときの目から afSight_ までの距離。
			float afMuzzle_[3];			//! 銃口(マズルフラッシュと弾の線を出す所)。
		};

		/**
		 * @struct RecoilStep
		 * @brief  リコイルパターンの1発ぶん。撃つたびにこの順で視点が跳ねる。
		 *         値は倍率で、実際の角度は武器の反動量(fRecoilPitch_/fRecoilYaw_)を掛けて決まる。
		 */
		struct RecoilStep
		{
			float fPitch_;	//! 上方向へ跳ねる量の倍率。
			float fYaw_;	//! 左右へ跳ねる量の倍率(正で右)。
		};

		/**
		 * @struct WeaponStatus
		 * @brief  武器ごとの静的パラメータ(データ)。
		 *         挙動そのものは全武器共通で、この数値だけを差し替えて銃の違いを表現する。
		 */
		struct WeaponStatus
		{
			const char* pName_;			//! 武器名(UI表示用)。
			float fFireInterval_;		//! 発射間隔(秒)。小さいほど連射が速い。点射では「点射と点射の間」。
			EnWeaponSlot enSlot_;		//! 武器の区分(メイン/サブ)。
			bool bIsDualWield_;			//! 二丁持ちか。見た目が2丁になり、撃つたびに左右の銃口が入れ替わる。
			EnWeaponType enDualType_;	//! 同じ銃を2丁揃えたときに変化する先。変化しないなら EnWeaponType::Num。
			EnFireMode enFireMode_;		//! 引き金の挙動(単発/連射/点射)。
			int iBurstCount_;			//! 点射で1回に撃つ発数(点射のときだけ使う)。
			float fBurstInterval_;		//! 点射の中の1発ごとの間隔(秒)。
			int iMaxAmmo_;				//! マガジン最大弾数。
			int iMaxReserveAmmo_;		//! 予備弾数の上限(サブ武器では使わない)。
			float fReloadTime_;			//! リロードにかかる時間(秒)。1発ずつ装填する武器では1発ぶんの時間。
			bool bIsShellReload_;		//! 1発ずつ装填するか(ショットガン)。途中で撃って止められる。
			float fDeployTime_;			//! 持ち替えてから撃てるようになるまでの時間(秒)。
			int iAttackPower_;			//! 1発の威力。散弾では1粒ぶん。
			int iPelletCount_;			//! 1発で飛ぶ弾の数(散弾)。普通の銃は1。
			int iPenetrateCount_;		//! 貫通して奥の敵に当たる数。0なら手前の1体で止まる。
			float fFalloffStart_;		//! この距離から威力が落ち始める。0なら落ちない。
			float fFalloffEnd_;			//! この距離で威力が下限まで落ちる。
			float fFalloffMinRate_;		//! 距離で落ちた威力の下限(倍率)。
			const char* pModelPath_;	//! 手に持つ武器モデルのファイルパス。
			float fModelScale_;			//! 表示サイズ倍率(自動サイズ合わせに対する倍率。1.0=標準)。
			float fViewModelForward_;	//! ビューモデルをカメラから前へ離す距離(大きい銃ほど離すとカメラにめり込みにくい)。
			/* ↓三人称(他プレイヤーから見た姿)で、手のボーンに持たせるときの合わせ込み。銃ごとにグリップの位置が違うので調整する。*/
			float fHandForward_;		//! 手のボーンから前へずらす距離。
			float fHandRight_;			//! 手のボーンから右へずらす距離。
			float fHandUp_;				//! 手のボーンから上へずらす距離。
			float fHandLength_;			//! 手に持たせたときの銃の長さ(世界の単位)。一人称の腕で持つときもこの大きさにする。
			WeaponViewHold stViewHold_;	//! 一人称の腕で持つ場所。
			float fRecoilPitch_;		//! 1発あたりに視点が跳ね上がる角度(ラジアン)。
			float fRecoilYaw_;			//! 1発あたりに視点が左右へブレる角度の最大値(ラジアン)。
			float fKickBack_;			//! 1発あたりに銃が手前へ下がる距離。
			float fSpreadHip_;			//! 腰だめ撃ちの弾の拡散角(ラジアン)。
			float fSpreadAds_;			//! 覗き込み(ADS)中の弾の拡散角(ラジアン)。
			float fSpreadPerShot_;		//! 1発撃つごとに増える拡散角(ラジアン)。連射でばらつく。
			float fMaxSpreadShot_;		//! 連射で増える拡散角の上限(ラジアン)。ここまで広がったら止まる。
			float fRecoilResetTime_;	//! 撃つのをやめてからリコイルパターンが先頭へ戻るまでの時間(秒)。
			float fAdsZoomRate_;		//! 覗き込み時の画角の倍率(小さいほど拡大される)。
			float fAdsSpeedRate_;		//! 覗き込み中の移動速度の倍率。
			const RecoilStep* pRecoilPattern_;	//! リコイルパターン(撃つ順に跳ねる方向が決まっている)。
			int iRecoilPatternCount_;			//! リコイルパターンの段数。
		};

		/**
		 * @file   Weapon.h
		 * @brief  データ駆動の武器クラス。
		 *         挙動(クールタイム・弾数・リロード)は全武器共通で、
		 *         EnWeaponTypeから引いたWeaponStatusのパラメータだけで銃の違いを表す。
		 *         パラメータの実体は Assets/data/weapon.json にあり、
		 *         WeaponStatusTable が読み込んだものをこのクラスが受け取る(数値調整にリビルドは要らない)。
		 *         命中判定はこのクラスでは行わない。Fire は「撃てたか」だけを返し、
		 *         弾を飛ばすのは持ち主(Player)が散弾数・貫通数を見て行う。
		 * @author Izumida Kiryu
		 * @date   2026/08/19
		 */
		class Weapon
		{
		public:
			/* コンストラクタとデストラクタ。*/
			Weapon() = default;
			virtual ~Weapon() = default;


		public:
			/**
			 * @brief 武器の種類を指定して初期化する。
			 * @param enType 武器の種類。
			 */
			void Init(EnWeaponType enType);

			/**
			 * @brief 毎フレームの更新処理(発射クールタイム・リロードの経過)。
			 * @param fDeltaTime       1フレームの経過時間(秒)。
			 * @param fActionSpeedRate リロードと構えの速さの倍率(アドレナリン中は1より大きくなる。発射間隔には掛けない)。
			 * @param fFocusedFireInterval 集中射撃の発射間隔（秒）。0は通常射撃。
			 * @param fFireSpeedRate 発射クールタイムを進める速度の倍率。
			 */
			void Update(float fDeltaTime, float fActionSpeedRate = 1.0f, float fFocusedFireInterval = 0.0f, float fFireSpeedRate = 1.0f);

			/**
			 * @brief 発射を試みる。
			 * @param vPosition  発射位置(銃口)。
			 * @param vDirection 発射方向(正規化済み)。
			 * @return 発射できたらtrue。クールタイム中・リロード中・弾切れならfalse。
			 */
			bool Fire(const Vector3& vPosition, const Vector3& vDirection);

			/**
			 * @brief リロードを開始する。
			 */
			void Reload();

			/**
			 * @brief この武器に持ち替える(構える動作を始める)。
			 *        リロード中だった場合は中断する(Apexと同じく持ち替えでキャンセルされる)。
			 */
			void Deploy();

			/**
			 * @brief リロードを中断する(突き飛ばしなど、手を使う動作をしたとき)。装填はされない。
			 */
			void CancelReload();


		/* ゲッター。*/
		public:
			/**
			 * @brief 武器名を取得する。
			 * @return 武器名。
			 */
			inline const char* GetName() const
			{
				return stStatus_.pName_;
			}

			/**
			 * @brief 武器の種類を取得する(武器ごとのモデル配列の添字などに使う)。
			 * @return 武器の種類。
			 */
			inline EnWeaponType GetType() const
			{
				return enType_;
			}

			/**
			 * @brief 手に持つ武器モデルのファイルパスを取得する。
			 * @return 武器モデルのパス。
			 */
			inline const char* GetModelPath() const
			{
				return stStatus_.pModelPath_;
			}

			/**
			 * @brief 武器モデルの表示スケールを取得する。
			 * @return 表示スケール。
			 */
			inline float GetModelScale() const
			{
				return stStatus_.fModelScale_;
			}

			/**
			 * @brief ビューモデルをカメラから前へ離す距離を取得する。
			 * @return 前方距離。
			 */
			inline float GetViewModelForward() const
			{
				return stStatus_.fViewModelForward_;
			}

			//! 三人称で手のボーンから前へずらす距離。
			inline float GetHandForward() const { return stStatus_.fHandForward_; }

			//! 三人称で手のボーンから右へずらす距離。
			inline float GetHandRight() const { return stStatus_.fHandRight_; }

			//! 三人称で手のボーンから上へずらす距離。
			inline float GetHandUp() const { return stStatus_.fHandUp_; }

			//! 手に持たせたときの銃の長さ(世界の単位)。三人称の手にも一人称の腕にもこの大きさで持たせる。
			inline float GetHandLength() const { return stStatus_.fHandLength_; }

			//! 一人称の腕で持つ場所(持ち方・グリップ・照準・マガジン)。
			inline const WeaponViewHold& GetViewHold() const { return stStatus_.stViewHold_; }

			/**
			 * @brief 現在の残弾数を取得する。
			 * @return 現在の残弾数。
			 */
			inline int GetCurrentAmmo() const
			{
				return iCurrentAmmo_;
			}

			//! リロードの進み具合(0=始まったところ, 1=完了間際)。演出に使う。1発ずつ装填する武器では1発ごとに0へ戻る。
			inline float GetReloadRate() const
			{
				/* リロード中でなければ0。*/
				if (!bIsReloading_ || stStatus_.fReloadTime_ <= 0.0f)
					return 0.0f;

				return 1.0f - (fReloadTimer_ / stStatus_.fReloadTime_);
			}

			//! 構えている途中か(この間は撃てない)。
			inline bool IsDeploying() const { return fDeployTimer_ > 0.0f; }

			//! 構え終わるまでの残りの割合(1=持ち替えた直後, 0=構え終わった)。銃を下から持ち上げる演出に使う。
			inline float GetDeployRemainRate() const
			{
				/* 持ち替え時間が無い武器は、すぐに構え終わっている。*/
				if (stStatus_.fDeployTime_ <= 0.0f || fDeployTimer_ <= 0.0f)
					return 0.0f;

				return (fDeployTimer_ < stStatus_.fDeployTime_) ? (fDeployTimer_ / stStatus_.fDeployTime_) : 1.0f;
			}

			//! 武器の区分(メイン/サブ)。
			inline EnWeaponSlot GetSlot() const { return stStatus_.enSlot_; }

			//! 予備弾数が無限か(サブ武器なら true)。
			inline bool IsInfiniteReserve() const { return stStatus_.enSlot_ == EnWeaponSlot::Sub; }

			//! 現在の予備弾数(無限の武器では常に上限を返す)。
			inline int GetReserveAmmo() const { return IsInfiniteReserve() ? stStatus_.iMaxReserveAmmo_ : iReserveAmmo_; }

			//! 落とした武器を拾い直すときに弾数を戻す。
			void RestoreAmmo(int iLoaded, int iReserve);

			//! マガジンに上限まで直接補充する。予備弾は消費しない。
			void AddLoadedAmmo(int iAmount);

			/**
			 * @brief 予備弾を補給する(上限を超えないよう切り詰める)。
			 * @param iAmount 補給する数。
			 * @return 実際に補給できた数(すでに満タンなら0)。
			 */
			inline int AddReserveAmmo(int iAmount)
			{
				/* 無限の武器は補給の必要がない。*/
				if (IsInfiniteReserve())
					return 0;

				/* 上限までの空きぶんだけ受け取る。*/
				const int iSpace = stStatus_.iMaxReserveAmmo_ - iReserveAmmo_;
				const int iAdd = (iAmount < iSpace) ? iAmount : iSpace;
				if (iAdd <= 0)
					return 0;

				iReserveAmmo_ += iAdd;
				return iAdd;
			}

			//! 予備弾数の上限。
			inline int GetMaxReserveAmmo() const { return stStatus_.iMaxReserveAmmo_; }

			/**
			 * @brief マガジンの最大弾数を取得する。
			 * @return マガジンの最大弾数。
			 */
			inline int GetMaxAmmo() const
			{
				return stStatus_.iMaxAmmo_;
			}

			/**
			 * @brief 1発の威力を取得する(散弾では1粒ぶん)。
			 * @return 1発の威力。
			 */
			inline int GetAttackPower() const
			{
				return stStatus_.iAttackPower_;
			}

			/**
			 * @brief 連射(フルオート)武器か。
			 * @return 押しっぱなしで連射できるならtrue。
			 */
			inline bool IsFullAuto() const
			{
				return stStatus_.enFireMode_ == EnFireMode::Auto;
			}

			//! 引き金の挙動(単発/連射/点射)。
			inline EnFireMode GetFireMode() const { return stStatus_.enFireMode_; }

			//! 点射の残りが撃たれるのを待っているか(持ち主はこれが true の間、引き金を引いていなくても Fire を呼ぶ)。
			inline bool IsBurstPending() const { return iBurstRemain_ > 0; }

			//! 次の射撃に必要な弾が装填されているか。
			bool HasAmmoToFire() const;

			//! 二丁持ちか。見た目を2丁にするか、銃口を左右へ振り分けるかの判断に使う。
			inline bool IsDualWield() const { return stStatus_.bIsDualWield_; }

			//! この銃を2丁揃えたときに変化する先。変化しないなら EnWeaponType::Num。
			inline EnWeaponType GetDualType() const { return stStatus_.enDualType_; }

			/**
			 * @brief 次の1発がどちらの銃口から出るか。
			 *        二丁持ちの点射は右から始まる。1丁の銃は常に右。
			 * @return 左の銃口から出るなら true。
			 */
			bool IsNextMuzzleLeft() const;

			//! 1発で飛ぶ弾の数(散弾)。普通の銃は1。
			inline int GetPelletCount() const { return (stStatus_.iPelletCount_ > 1) ? stStatus_.iPelletCount_ : 1; }

			//! 貫通して奥の敵に当たる数。0なら手前の1体で止まる。
			inline int GetPenetrateCount() const { return (stStatus_.iPenetrateCount_ > 0) ? stStatus_.iPenetrateCount_ : 0; }

			//! 1発ずつ装填する武器か(ショットガン)。
			inline bool IsShellReload() const { return stStatus_.bIsShellReload_; }

			/**
			 * @brief 距離による威力の倍率を求める。近いほど痛く、遠いと下限まで落ちる。
			 * @param fDistance 撃った位置から命中点までの距離。
			 * @return 威力に掛ける倍率(下限〜1)。
			 */
			float CalcFalloffRate(float fDistance) const;

			//! 1発あたりに視点が跳ね上がる角度(ラジアン)。
			inline float GetRecoilPitch() const { return stStatus_.fRecoilPitch_; }

			//! 1発あたりに視点が左右へブレる角度の最大値(ラジアン)。
			inline float GetRecoilYaw() const { return stStatus_.fRecoilYaw_; }

			//! 1発あたりに銃が手前へ下がる距離。
			inline float GetKickBack() const { return stStatus_.fKickBack_; }

			//! 腰だめ撃ちの弾の拡散角(ラジアン)。
			inline float GetSpreadHip() const { return stStatus_.fSpreadHip_; }

			//! 覗き込み(ADS)中の弾の拡散角(ラジアン)。
			inline float GetSpreadAds() const { return stStatus_.fSpreadAds_; }

			//! 1発撃つごとに増える拡散角(ラジアン)。
			inline float GetSpreadPerShot() const { return stStatus_.fSpreadPerShot_; }

			//! 連射で増える拡散角の上限(ラジアン)。
			inline float GetMaxSpreadShot() const { return stStatus_.fMaxSpreadShot_; }

			//! 覗き込み時の画角の倍率(小さいほど拡大される)。
			inline float GetAdsZoomRate() const { return stStatus_.fAdsZoomRate_; }

			//! 覗き込み中の移動速度の倍率。
			inline float GetAdsSpeedRate() const { return stStatus_.fAdsSpeedRate_; }

			//! 直前に撃った1発ぶんのリコイル(パターンから取り出した跳ね方)。
			inline const RecoilStep& GetLastRecoilStep() const { return stLastRecoilStep_; }

			/**
			 * @brief リロード中か。
			 * @return リロード中ならtrue。
			 */
			inline bool IsReloading() const
			{
				return bIsReloading_;
			}


		private:
			/**
			 * @brief リロードの1回ぶんが終わったときの装填処理。
			 *        普通の銃はマガジンを満たして終わり、1発ずつ装填する銃は1発入れて続きがあればもう1回始める。
			 */
			void FinishReloadStep();


		private:
			WeaponStatus	stStatus_ = {};						//! この武器のパラメータ。
			EnWeaponType	enType_ = EnWeaponType::Handgun;	//! 武器の種類。
			int				iCurrentAmmo_ = 0;					//! 現在の残弾数。
			int				iReserveAmmo_ = 0;					//! 現在の予備弾数(メイン武器のみ減る)。
			float			fFireTimer_ = 0.0f;					//! 発射クールタイムの残り(秒)。
			float			fReloadTimer_ = 0.0f;				//! リロードの残り時間(秒)。
			bool			bIsReloading_ = false;				//! リロード中かどうか。
			int				iBurstRemain_ = 0;					//! 点射で残っている発数。0なら点射の途中ではない。
			float			fFocusedFireInterval_ = 0.0f;		//! 集中射撃中の発射間隔。0 のときは通常射撃。
			int				iRecoilIndex_ = 0;					//! リコイルパターンの現在位置(撃つたびに進む)。
			float			fDeployTimer_ = 0.0f;				//! 構え終わるまでの残り時間(秒)。
			float			fRecoilResetTimer_ = 0.0f;			//! 撃つのをやめてからの経過時間(秒)。一定時間でパターンが最初へ戻る。
			RecoilStep		stLastRecoilStep_ = { 0.0f, 0.0f };	//! 直前に撃った1発ぶんの跳ね方。
			bool			bIsNextMuzzleLeft_ = false;			//! 次の1発が左の銃口から出るか(二丁持ちのみ撃つたびに入れ替わる)。
		};
	}
}
