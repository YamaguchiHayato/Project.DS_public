#include "stdafx.h"
#include "CharacterAnimBank.h"

namespace nsApp
{
	namespace
	{
		/** @def
		 * @brief アニメーション登録用のマクロ。
		 * @details ANIM_LIST::Idle, "Idle", true のように使う。
		 */
#define ANIM_ENTRY(Name, Loop) { ANIM_LIST::Name, #Name, Loop }

		/** @def
		 * @brief 登録値と違う場合に活用。
		 */
#define ANIM_ENTRY_AS(Name, Stem, Loop) { ANIM_LIST::Name, Stem, Loop }

		/* コモンゾンビ。 */
		const CharacterAnimEntry kCommonAnimEntries_[] =
		{
			/* true … 連続再生。　false … 一度再生 */
			ANIM_ENTRY(Idle, true),
			ANIM_ENTRY(Walk, true),	
			ANIM_ENTRY(Run, true),
			ANIM_ENTRY(Attack, true),
		};

		/* 爆発ゾンビ。*/
		const CharacterAnimEntry kBomberAnimEntries_[] =
		{
			ANIM_ENTRY(Idle, true),
			ANIM_ENTRY(Run, true),
			ANIM_ENTRY_AS(Attack, "Roar", false),
			ANIM_ENTRY_AS(Death, "Ddeath", false),	
			ANIM_ENTRY(Hit, false),
		};

		/* 操作キャラ。*/
		const CharacterAnimEntry kPlayerAnimEntries_[] =
		{
			ANIM_ENTRY(Idle, true),
			ANIM_ENTRY(Walk, true),
			ANIM_ENTRY(Run, true),
			ANIM_ENTRY(WinPause, true),
		};

		/* バイル。*/
		const CharacterAnimEntry BILE_ANIM_ENTRIES[] =
		{
			/* true … 連続再生。 false … 一度再生。*/
			ANIM_ENTRY(Idle, true),
			ANIM_ENTRY(Walk, true),
			ANIM_ENTRY_AS(Attack, "Bite", false),	//! 吐く。Attack ステートに載せる。
			ANIM_ENTRY_AS(Melee, "Attack", false),
			ANIM_ENTRY(Death, false),
		};

		/* バイル用バンク。パス末尾の / を忘れない。*/
		const CharacterAnimBank kBiteAnimBank_ =
		{
			CharacterModelType::Bite,
			"Assets/animData/zombie/Bite/",
			BILE_ANIM_ENTRIES,
			static_cast<int>(sizeof(BILE_ANIM_ENTRIES) / sizeof(BILE_ANIM_ENTRIES[0])),
		};

		/* コモンゾンビ。*/
		const CharacterAnimBank kCommonAnimBank_ =
		{
			CharacterModelType::Common,
			"Assets/animData/zombie/",
			kCommonAnimEntries_,
			static_cast<int>(sizeof(kCommonAnimEntries_) / sizeof(kCommonAnimEntries_[0])),
		};


		const CharacterAnimBank kThirdAnimBank_ =
		{
			CharacterModelType::Bomber,
			"Assets/animData/zombie/Bomber/",
			kBomberAnimEntries_,
			static_cast<int>(sizeof(kBomberAnimEntries_) / sizeof(kBomberAnimEntries_[0])),
		};


		/*  操作キャラ。 */
		const CharacterAnimBank kSurvivorAnimBank_ =
		{
			CharacterModelType::Survivor,
			"Assets/animData/player/",
			kPlayerAnimEntries_,
			static_cast<int>(sizeof(kPlayerAnimEntries_) / sizeof(kPlayerAnimEntries_[0])),
		};


		/* すべてのアニメバンクを配列にまとめる。*/
		const CharacterAnimBank* kAllCharacterAnimBanks_[] =
		{
			&kBiteAnimBank_,
			&kCommonAnimBank_,
			&kThirdAnimBank_,
			&kSurvivorAnimBank_,
		};

#undef ANIM_ENTRY
#undef ANIM_ENTRY_AS
	}


	const CharacterAnimBank* FindCharacterAnimBank(CharacterModelType characterType)
	{
		/* 初回だけ map を構築する。*/
		static const std::unordered_map<CharacterModelType, const CharacterAnimBank*> s_map = []
			{
				/* キャラクター種別からアニメバンクへのマップを作る。*/
				std::unordered_map<CharacterModelType, const CharacterAnimBank*> map;

				/* すべてのアニメバンクをマップに登録する。*/
				for (const CharacterAnimBank* pBank : kAllCharacterAnimBanks_)
					map[pBank->type] = pBank;

				/* マップを返す。*/
				return map;
			}();

		/* マップからキャラクター種別に対応するアニメバンクを探す。*/
		auto it = s_map.find(characterType);
		if (it == s_map.end())
			return nullptr;

		/* 見つかった場合はアニメバンクを返す。*/
		return it->second;
	}
}