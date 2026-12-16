#pragma once
#include <cstdint>


namespace nsApp
{
	namespace nsData
	{
		/**
		 * @enum EnDifficultyEffect。
		 * @brief 一部の難易度に適応する特殊効果の種類を管理。
		 */
		enum EnDifficultyEffect : uint32_t
 		{
			enDifficultyEffect_None = 0,			//! 特殊効果なし。

			/* todo 効果は後ほど考える。*/
			enDifficultyEffect_Reserved1 = 1 << 0,	//! 効果①。
			enDifficultyEffect_Reserved2 = 1 << 1,	//! 効果②。
		};


		/**
		 * @struct DifficultyParam
		 * @brief  難易度ごとの敵ステータス乗算倍率。
		 */
		struct DifficultyParam
		{
			float hpRate = 1.0f;		//! 敵 HP 倍率。
			float attackRate = 1.0f;	//! 敵攻撃力倍率。
			float searchRate = 1.0f;	//! 敵索敵範囲倍率。
			float spawnRate = 1.0f;		//! 敵スポーン間隔倍率。
			uint32_t effectFlag = 0;	//! 難易度に適応する特殊効果のフラグ。
		};


		/**
		 * @enum  EnDifficulty
		 * @brief 難易度を管理する列挙。
		 * @date  2026/12/11: 基礎的な難易度を作成。
		 */
		enum class  EnDifficulty : uint8_t
		{
			enTutorial = 0x000,	//! チュートリアル → 動画を交えて操作説明。
			enEasy,			    //! 簡単 → 簡単すぎてあくび。。
			enHard,				//! 難しい → 難しすぎて頭が痛い。
			enLunastic,			//! 狂気 → クリアで来たら人間じゃない。		
			enCount,			//! カウント。
			enNone				//! 選択なし。
		};


		/**
		 * @class DifficultySetting
		 * @brief 選択中の難易度と、難易度別パラメータを管理するクラス。
		 * @autor Yamaguchi Hayato
		 * @date	 2026/12/11: 新規作成。
		 */
		class DifficultySetting
		{
		public:
			/**
			 * @brief  シングルトンインスタンスを取得する。
			 * @return DifficultySetting の参照。
			 */
			static DifficultySetting& Get()
			{
				/* 初回呼び出し時に生成して返す。*/
				static DifficultySetting stInstance;
				return stInstance;
			};

			/**
			 * @brief 選択された難易度の情報を保持する。
			 * @param difficulty 難易度を管理する列挙型。
			 */
			inline void SetDifficulty(EnDifficulty difficulty)
			{
				difficulty_ = difficulty;
			}

			/**
			 * @brief  現在の難易度を取得する。
			 * @return 選択中の難易度。
			 */
			inline EnDifficulty GetDifficulty() const
			{
				/* 保持している難易度を返す。*/
				return difficulty_;
			}

			/**
			 * @brief 難易度ごとに乗算するパラーメーターの値を取得する。
			 * @return 最終的な
			 */
			const DifficultyParam& GetParameter() const;

			/**
			 * @brief  指定した特殊効果が現在の難易度で有効か判定する。
			 * @param  enEffect 判定したい効果フラグ。
			 * @return 有効なら true。
			 */
			inline bool HasEffect(EnDifficultyEffect enEffect) const
			{
				/* ビットマスクで有効判定を行う。*/
				return (GetParameter().effectFlag & static_cast<uint32_t>(enEffect)) != 0;
			}



		private:
			/* コンストラクタとデストラクタ。*/
			DifficultySetting() = default;
			virtual ~DifficultySetting() = default;

			/* コンストラクタとデストラクタのコピー&ムーブを禁止する。*/
			DifficultySetting(const DifficultySetting&) = delete;
			DifficultySetting& operator =(const DifficultySetting&) = delete;


		private:
			EnDifficulty difficulty_ = EnDifficulty::enNone; //! 最初は未選択で初期化。

		};
	}
}