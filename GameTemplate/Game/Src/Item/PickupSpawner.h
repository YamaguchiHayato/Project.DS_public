#pragma once
#include "Src/Item/PickupSpawnSetting.h"
#include "Src/System/RayTest/RaycastQuery.h"

namespace nsApp
{
	namespace nsItem
	{
		/**
		 * @file   PickupSpawner.h
		 * @brief  配置表(TSV)を読んで、物資をステージへ1回だけ撒く係。
		 * @details 「どこに置くか」「何を置くか」の両方を毎回抽選するので、
		 *          ニューゲームのたびに配置も落ちている銃の種類も変わる。
		 *          敵と違って時間で湧かせる必要が無いので、GameObject にはしていない。
		 *          シーンの開始時に Spawn を1回呼ぶだけで使える。
		 *          高さはレイで床に合わせ、コンテナの上や中・壁の中に当たった位置は引き直す。
		 *          そのため、ステージの当たり判定を物理ワールドへ登録してから呼ぶこと。
		 * @author Izumida Kiryu
		 * @date   2026/10/26
		 * @date   2026/11/26 床に合わせる処理と、置いた物資どうしを離す処理を追加。
		 */
		class PickupSpawner
		{
		public:
			/* コンストラクタとデストラクタ。*/
			PickupSpawner() = default;
			virtual ~PickupSpawner() = default;


		public:
			/**
			 * @brief 配置表を読んで物資を撒く。
			 * @param pFilePath 配置表(TSV)のファイルパス。
			 * @return 1つでも置けたら true。表が読めなければ false(物資なしで続行する)。
			 */
			bool Spawn(const char* pFilePath);
			//! ステージ上の指定位置へヴァルプルギスのレリックを配置する。
			void SpawnValpurgisRelic(const Vector3& position);


		private:
			/**
			 * @brief 1つぶんの抽選をして、当たりなら物資を1つ置く。
			 * @param stSetting その地点の設定。
			 * @return 置いたら true。確率に外れた場合、置ける床が無かった場合、名前が分からなかった場合は false。
			 */
			bool PlaceOne(const PickupSpawnSetting& stSetting);

			/**
			 * @brief 設定の範囲(円か四角)の中から、ランダムにずらした位置を作る。
			 * @param stSetting その地点の設定。
			 * @return 置く位置の候補。高さは表に書いた値のまま。
			 */
			Vector3 MakeScatteredPosition(const PickupSpawnSetting& stSetting) const;

			/**
			 * @brief 範囲の中から、床の上で、ほかの物資と離れた位置を探す。見つからなければ引き直す。
			 * @param stSetting   その地点の設定。
			 * @param vOutPosition 見つけた位置(床の上)。
			 * @return 見つかったら true。
			 */
			bool TryFindPosition(const PickupSpawnSetting& stSetting, Vector3& vOutPosition) const;

			/**
			 * @brief 候補の真上から床へレイを飛ばし、物資を置ける床かを調べる。
			 * @param vCandidate 置く位置の候補。高さは床の目安。
			 * @param vOutFloor  見つけた床の位置。
			 * @return 置ける床なら true。床が無い・高すぎる(コンテナの上)・上に物がある(コンテナや壁の中)なら false。
			 */
			bool FindFloorPosition(const Vector3& vCandidate, Vector3& vOutFloor) const;

			/**
			 * @brief すでに置いた物資に近すぎるか。
			 * @param vPosition 調べる位置。
			 * @return 近すぎれば true。
			 */
			bool IsTooCloseToPlaced(const Vector3& vPosition) const;


		private:
			nsSystem::RaycastQuery stRaycastQuery_;		//! 床を探すレイの問い合わせ。
			std::vector<Vector3> vecPlacedPositions_;	//! この Spawn で置いた物資の位置。重なりを避けるために使う。
		};
	}
}
