#include "stdafx.h"
#include "Src/Item/PickupSpawner.h"
#include "Src/Item/Pickup.h"
#include "Src/Data/WeaponStatusTable.h"

namespace
{
	const float fTwoPi_ = 6.2831853f;	//! 一周の角度(ラジアン)。
	const int iPositionRetryCount_ = 24;		//! 置けない位置だったときに、範囲の中で引き直す回数。
	const float fFloorRayUp_ = 600.0f;			//! 床レイの始点を、表の高さより上げる量。コンテナ(高さ約380)より高くする。
	const float fFloorRayDown_ = 600.0f;		//! 床レイの終点を、表の高さより下げる量。
	const float fFloorMaxAbove_ = 80.0f;		//! 表の高さよりこれ以上高い面は、コンテナの上などとみなして置かない。
	const float fCeilingCheckOffset_ = 5.0f;	//! 上に物が無いかを見るレイを、床から浮かせて始める量。
	const float fPlacedClearance_ = 250.0f;		//! ほかの物資とのXZの最短距離。重なって1つに見えないようにする。

	/**
	 * @brief 2点のXZ距離を返す。
	 * @param vA 一方の座標。
	 * @param vB もう一方の座標。
	 * @return XZ平面上の距離。
	 */
	float DistanceXZ(const Vector3& vA, const Vector3& vB)
	{
		const float fDx = vA.x - vB.x;
		const float fDz = vA.z - vB.z;
		return sqrtf(fDx * fDx + fDz * fDz);
	}

	/**
	 * @struct PickupTypeName
	 * @brief  配置表に書く物資の名前と、種類の対応。
	 */
	struct PickupTypeName
	{
		const char* pName_;							//! 表に書く名前。
		nsApp::nsItem::EnPickupType enType_;		//! 対応する種類。
	};

	/* 銃以外の物資の名前。銃の名前は weapon.json のキー名をそのまま使うので、ここには並べない。*/
	const PickupTypeName PICKUP_TYPE_NAME_TABLE[] =
	{
		{ "Ammo",		nsApp::nsItem::EnPickupType::Ammo },
		{ "Medkit",		nsApp::nsItem::EnPickupType::Medkit },
		{ "PipeBomb",	nsApp::nsItem::EnPickupType::PipeBomb },
		{ "Pills",		nsApp::nsItem::EnPickupType::Pills },
		{ "Adrenaline",	nsApp::nsItem::EnPickupType::Adrenaline },
	};

	/**
	 * @brief 0〜1の乱数を返す。
	 * @return 0〜1の乱数。
	 */
	float Random01()
	{
		return static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
	}

	/**
	 * @brief 配置表に書かれた名前を、銃以外の物資の種類へ変換する。
	 * @param sName     表に書かれた名前。
	 * @param enOutType 変換した種類。
	 * @return 知っている名前なら true。
	 */
	bool ToPickupType(const std::string& sName, nsApp::nsItem::EnPickupType& enOutType)
	{
		for (const PickupTypeName& stEntry : PICKUP_TYPE_NAME_TABLE)
		{
			if (sName != stEntry.pName_)
				continue;

			enOutType = stEntry.enType_;
			return true;
		}

		return false;
	}
}

namespace nsApp
{
	namespace nsItem
	{
		bool PickupSpawner::Spawn(const char* pFilePath)
		{
			/*
			 * 配置表を読む。読めなければ物資は置かない(ステージ自体は遊べるようにしておく)。
			 * ただし黙っていると「物資が1つも出ない」原因に気づけないので、知らせてから戻る。
			 */
			std::vector<PickupSpawnSetting> vecSettings;
			if (!nsK2EngineLow::nsSystem::nsTSVFile::TSVTableLoader::LoadList(pFilePath, vecSettings))
			{
				DebugPrintW(L"[PickupSpawner] 配置表が読めないか、使える行が1つもありません: %hs\n", pFilePath);
				return false;
			}

			/* 前回の Spawn で置いた位置は、今回の重なり判定に使わない。*/
			vecPlacedPositions_.clear();

			/* 1行につき count の数だけ抽選する。1つずつ確率と候補を引き直す。*/
			for (const PickupSpawnSetting& stSetting : vecSettings)
			{
				for (int iNo = 0; iNo < stSetting.iCount_; ++iNo)
					PlaceOne(stSetting);
			}

			/* 何個置けたかを知らせる(表を書き換えたときの確認用)。*/
			DebugPrintW(L"[PickupSpawner] %d 個の物資を置きました: %hs\n", static_cast<int>(vecPlacedPositions_.size()), pFilePath);

			return !vecPlacedPositions_.empty();
		}


		bool PickupSpawner::PlaceOne(const PickupSpawnSetting& stSetting)
		{
			/* 物資が出るかを決める。外れたら何も置かない。*/
			if (Random01() > stSetting.fChance_)
				return false;

			/* 候補から1つ選ぶ。同じ名前を2回書けば、そのぶん出やすくなる。*/
			const int iCandidateCount = static_cast<int>(stSetting.vecCandidates_.size());
			const int iIndex = static_cast<int>(Random01() * static_cast<float>(iCandidateCount));
			const std::string& sName = stSetting.vecCandidates_[(iIndex < iCandidateCount) ? iIndex : (iCandidateCount - 1)];

			/*
			 * 範囲の中から、床の上で、ほかの物資と離れた位置を探す。
			 * 見つからなければ置かない(宙に浮いた物資や、コンテナに埋まった物資を出さない)。
			 */
			Vector3 vPosition = Vector3::Zero;
			if (!TryFindPosition(stSetting, vPosition))
			{
				DebugPrintW(L"[PickupSpawner] 置ける床が見つかりませんでした: %hs (%.0f, %.0f, %.0f)\n",
					sName.c_str(), stSetting.vCenter_.x, stSetting.vCenter_.y, stSetting.vCenter_.z);
				return false;
			}

			/* まず銃の名前として探す。weapon.json のキー名がそのまま使える。*/
			nsWeapon::EnWeaponType enWeaponType = nsWeapon::EnWeaponType::Handgun;
			if (nsData::WeaponStatusTable::FindTypeByName(sName.c_str(), enWeaponType))
			{
				NewGO<Pickup>(0, "pickup")->SetupWeapon(enWeaponType, vPosition);
				vecPlacedPositions_.push_back(vPosition);
				return true;
			}

			/* 銃でなければ、それ以外の物資として探す。*/
			EnPickupType enPickupType = EnPickupType::Ammo;
			if (ToPickupType(sName, enPickupType))
			{
				NewGO<Pickup>(0, "pickup")->Setup(enPickupType, vPosition);
				vecPlacedPositions_.push_back(vPosition);
				return true;
			}

			/*
			 * どちらの名前でもなかった。打ち間違いか、まだ実装していない物資。
			 * 勝手に別のものを置くと気づけないので、何も置かずに知らせるだけにする。
			 */
			DebugPrintW(L"[PickupSpawner] 配置表に知らない名前があります: %hs\n", sName.c_str());
			return false;
		}


		Vector3 PickupSpawner::MakeScatteredPosition(const PickupSpawnSetting& stSetting) const
		{
			/* ばらつかせないなら中心をそのまま使う。*/
			if (!stSetting.IsScattered())
				return stSetting.vCenter_;

			/* 四角い範囲なら、幅と奥行きの中へ偏りなく散らす。通路や格納庫のような長方形の区画向け。*/
			if (stSetting.IsRectangle())
			{
				Vector3 vPosition = stSetting.vCenter_;
				vPosition.x += (Random01() - 0.5f) * stSetting.fWidth_;
				vPosition.z += (Random01() - 0.5f) * stSetting.fDepth_;
				return vPosition;
			}

			/*
			 * 円の中に偏りなく散らす。
			 * 半径に平方根を掛けないと中心へ寄ってしまう(EnemySpawner と同じ作法)。
			 */
			const float fAngle = Random01() * fTwoPi_;
			const float fLength = sqrtf(Random01()) * stSetting.fRadius_;

			Vector3 vPosition = stSetting.vCenter_;
			vPosition.x += cosf(fAngle) * fLength;
			vPosition.z += sinf(fAngle) * fLength;

			return vPosition;
		}


		bool PickupSpawner::TryFindPosition(const PickupSpawnSetting& stSetting, Vector3& vOutPosition) const
		{
			/* ばらつかせない行は同じ場所を何度引いても同じなので、1回だけ調べる。*/
			const int iTryCount = stSetting.IsScattered() ? iPositionRetryCount_ : 1;

			for (int iTry = 0; iTry < iTryCount; ++iTry)
			{
				/* 床が無い・コンテナの上や中・壁の中なら、別の位置を引き直す。*/
				Vector3 vFloor = Vector3::Zero;
				if (!FindFloorPosition(MakeScatteredPosition(stSetting), vFloor))
					continue;

				/*
				 * ほかの物資に近すぎる位置も引き直す。
				 * ただし場所を決め打ちした行は、書いた人の意図を優先して離さない。
				 */
				if (stSetting.IsScattered() && IsTooCloseToPlaced(vFloor))
					continue;

				vOutPosition = vFloor;
				return true;
			}

			return false;
		}


		void PickupSpawner::SpawnValpurgisRelic(const Vector3& position)
		{
			/* 配置点の床が障害物でふさがっていたら、同じ区画の近くを探す。 */
			Vector3 floor; // レリックを置ける床面の座標。
			const Vector3 nearby = position + Vector3(400.0f, 0.0f, -250.0f); // 第1候補がふさがっていた場合の近傍候補。
			const Vector3 farther = position + Vector3(1050.0f, 0.0f, 0.0f); // 近傍候補もふさがっていた場合の候補。
			if (!FindFloorPosition(position, floor) && !FindFloorPosition(nearby, floor) && !FindFloorPosition(farther, floor))
			{
				DebugPrintW(L"[Valpurgis] No valid floor for relic\n");
				return;
			}

			NewGO<Pickup>(0, "valpurgisRelic")->SetupValpurgisRelic(floor);
		}


		bool PickupSpawner::FindFloorPosition(const Vector3& vCandidate, Vector3& vOutFloor) const
		{
			/* 候補の真上から真下へレイを飛ばし、ステージの当たり判定か地面に当てる。*/
			Vector3 vFrom = vCandidate;
			vFrom.y += fFloorRayUp_;

			Vector3 vTo = vCandidate;
			vTo.y -= fFloorRayDown_;

			const nsSystem::RaycastHit stHit = stRaycastQuery_.Trace(vFrom, vTo);
			if (!stHit.bHit_)
				return false;

			/* 表に書いた床の高さより明らかに高い面は、コンテナの上などとみなす(プレイヤーが登れない)。*/
			if (stHit.vHitPos_.y - vCandidate.y > fFloorMaxAbove_)
				return false;

			/*
			 * 当たった面の上に物が無いかも確かめる。
			 * 物理ワールドのレイは「当たり判定が別のもの同士では、いちばん近い面を返すとは限らない」
			 * (地面とステージは別の当たり判定)ので、コンテナの屋根を飛ばして下の地面を返すことがある。
			 * 床から真上へレイを戻して何かに当たれば、コンテナの中か壁の中にいる。
			 */
			Vector3 vUpFrom = stHit.vHitPos_;
			vUpFrom.y += fCeilingCheckOffset_;

			const nsSystem::RaycastHit stUpHit = stRaycastQuery_.Trace(vUpFrom, vFrom);
			if (stUpHit.bHit_)
				return false;

			vOutFloor = stHit.vHitPos_;
			return true;
		}


		bool PickupSpawner::IsTooCloseToPlaced(const Vector3& vPosition) const
		{
			/* 高さは見ずに、水平の距離だけで比べる(拾える範囲の判定と同じ)。*/
			for (const Vector3& vPlaced : vecPlacedPositions_)
			{
				if (DistanceXZ(vPosition, vPlaced) < fPlacedClearance_)
					return true;
			}

			return false;
		}
	}
}
