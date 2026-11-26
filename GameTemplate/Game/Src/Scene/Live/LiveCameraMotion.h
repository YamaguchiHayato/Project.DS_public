#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace nsApp
{
	namespace nsScene
	{
		/**
		 * @file   LiveCameraMotion.h
		 * @brief  ウイニングライブのカメラを、MMD のカメラのモーション(VMD)で動かす。
		 * @author Izumida Kiryu
		 * @date   2026/11/17
		 * @details 曲の時刻(秒)から VMD のフレームを求め、前後のキーを補間して、位置・注視点・上・画角を共用のカメラへ入れる。
		 *          踊り手とは切り離してある(踊り手の描画にカメラを動かさせない)。シーンが毎フレーム Apply() を呼ぶ。
		 *          エンジンの PMXRender のカメラ VMD は使わない。あちらは画角を反映せず、座標の変換が注視点とカメラ位置で食い違っているため。
		 * @note   座標: このエンジンのワールドは MMD と同じ左手系(モデルは -Z を向く)なので、VMD の値をそのまま使う。
		 *         VMDLoader はカメラのキーを読むときに Z と回転の X・Y の符号を反転して持つので、Load() でそれを元に戻す。
		 */
		class LiveCameraMotion
		{
		public:
			/* コンストラクタとデストラクタ。*/
			LiveCameraMotion() = default;
			virtual ~LiveCameraMotion() = default;


		public:
			/**
			 * @brief カメラのモーションを読む。
			 * @param sPath VMD のパス。
			 * @param fFps  VMD の1秒あたりのフレーム数(ふつうの MMD は 30、60fps 版の MMD は 60)。
			 * @return カメラのキーが1つ以上あれば true。
			 */
			bool Load(const std::string& sPath, float fFps);

			/**
			 * @brief 読めていて、カメラを動かせるか。
			 */
			inline bool IsValid() const
			{
				return !vecKeys_.empty();
			}

			/**
			 * @brief その時刻のカメラを共用のカメラ(g_camera3D)へ入れる。
			 * @param fSecond 曲の頭からの秒数。
			 */
			void Apply(float fSecond) const;

			/**
			 * @brief カメラのモーションの長さ(秒)。
			 */
			float GetEndSecond() const;

			/**
			 * @brief ある時間だけカメラをずらす(位置と注視点を同じだけ動かす)。重なった時間は足し合わせる。
			 * @param fStartSecond ずらし始める時刻(秒。Apply に渡す時刻と同じ数え方)。
			 * @param fEndSecond   ずらし終える時刻(秒。この時刻はもうずらさない)。
			 * @param afOffset     ずらす量(MMD の単位)。
			 * @note  別のゲームのステージ用に作られたカメラが、置いたステージのモデルの床の中に入るカットを逃がすのに使う。
			 */
			void AddShift(float fStartSecond, float fEndSecond, const float afOffset[3]);


		private:
			/**
			 * @struct Key
			 * @brief カメラのキー1つ(MMD の値のまま)。
			 */
			struct Key
			{
				float fFrame = 0.0f;			//! フレーム番号。
				float afInterest[3] = {};		//! 注視点。
				float afRotate[3] = {};			//! 回転(ラジアン。x: 上下, y: 左右, z: ひねり)。
				float fDistance = 0.0f;			//! 注視点からの距離(MMD では手前が負)。
				float fViewAngleDegree = 30.0f;	//! 画角(度)。
				uint8_t aInterp[6][4] = {};		//! 補間曲線(X・Y・Z・回転・距離・画角)。各 x1, x2, y1, y2(0〜127)。
			};

			/**
			 * @brief 補間曲線の進み具合を求める。
			 * @param aCurve 曲線(x1, x2, y1, y2)。
			 * @param fRate  キーの間の割合(0〜1)。
			 * @return 曲線に沿った割合(0〜1)。
			 */
			static float EvalCurve(const uint8_t aCurve[4], float fRate);


			/**
			 * @struct Shift
			 * @brief ある時間だけカメラをずらす量。
			 */
			struct Shift
			{
				float fStartSecond = 0.0f;		//! ずらし始める時刻(秒)。
				float fEndSecond = 0.0f;		//! ずらし終える時刻(秒)。
				float afOffset[3] = {};			//! ずらす量。
			};


		private:
			std::vector<Key> vecKeys_;		//! キー(フレームの順)。
			std::vector<Shift> vecShifts_;	//! ある時間だけカメラをずらす量(AddShift)。
			float fFps_ = 30.0f;			//! 1秒あたりのフレーム数。
		};
	}
}
