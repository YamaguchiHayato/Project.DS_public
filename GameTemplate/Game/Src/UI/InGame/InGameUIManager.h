/**
 * InGameUIManager.h
 *
 * インゲームのUIを管理
 */
#pragma once

#include "Weapon.h"

namespace nsApp
{
	enum EnNotifyType
	{
		enNotifiType_HPBar,
		enNotifiType_WeaponFrame,
		enNotifyType_None,
	};


	struct INotify
	{
		EnNotifyType notifyType_;
		//
		INotify(EnNotifyType type) : notifyType_(type) {}
	};	


	//HPバー
	struct HPBarNotify :public INotify
	{
		//プレイヤーHP
		uint8_t  prayerHP_ = 0;
		//プレイヤー最大HP
		uint8_t  prayerMaxHP_ = 0;
		//
		HPBarNotify()
			: INotify(enNotifiType_HPBar)
		{}
	};

	//武器枠
	struct WeaponFrameNotify :public INotify
	{
		//メイン武器マガジン内弾数
		uint8_t mainCurrentShots_ = 0;
		//メイン武器予備弾数
		uint16_t mainReserveShots_ = 0;
		//サブ武器マガジン内弾数
		uint8_t subCurrentShots_ = 0;
		//装備中のメイン武器
		nsWeapon::EnWeaponType equippedMainWeapon_ = nsWeapon::EnWeaponType::Num;
		//変更するメイン武器
		nsWeapon::EnWeaponType changeMainWeapon_ = nsWeapon::EnWeaponType::Num;
		//装備中のサブ武器
		nsWeapon::EnWeaponType equippedSubWeapon_ = nsWeapon::EnWeaponType::Num;
		//変更するサブ武器
		nsWeapon::EnWeaponType changeSubWeapon_ = nsWeapon::EnWeaponType::Num;
		//構えている武器種
		nsWeapon::EnWeaponSlot aimingWeapon_ = nsWeapon::EnWeaponSlot::Num;
		//変更する構えている武器種
		nsWeapon::EnWeaponSlot changeAimingWeapon_ = nsWeapon::EnWeaponSlot::Num;
		//
		WeaponFrameNotify()
			: INotify(enNotifiType_WeaponFrame)
		{}
	};



	namespace nsUI
	{
		class HPBar;
		class WeaponFrame;

		class InGameUIManager
		{
		private:
			/** 通知リスト */
			std::vector<INotify*> notifyList_;
			/** HPバー */
			HPBar* hpBar_ = nullptr;
			/** 武器枠 */
			WeaponFrame* weaponFrame_ = nullptr;


		private:
			InGameUIManager();
			~InGameUIManager();


		public:
			void Update();


		public:
			/** 通知を追加 */
			void AddNotify(INotify* notify)
			{
				notifyList_.push_back(notify);
			}


		private:
			/** 自身のインスタンス */
			static InGameUIManager* instance_;


		public:
			/** InGameUIManagerのインスタンスを作成 */
			static void CreateInstance()
			{
				if (!instance_) instance_ = new InGameUIManager();
			}
			/** InGameUIManagerのインスタンスを削除 */
			static void DeleteInstance()
			{
				if (instance_) {
					delete instance_;
					instance_ = nullptr;
				}
			}
			/** InGameUIManagerのインスタンスを取得 */
			static InGameUIManager* GetInstance() { return instance_; }
		};
	}
}


