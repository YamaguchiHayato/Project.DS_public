#pragma once
#include "Weapon.h"

namespace nsApp
{
	namespace nsUI
	{
		class UICanvas;
		class ImageUI;
		class NumberUI;
		class Weapon;


		/**
		 * @file WeaponFrame.h
		 * @author Nagami rin
		 * @date 2026/11/2
		 */
		class WeaponFrame : public IGameObject
		{
		public:
			WeaponFrame();
			~WeaponFrame();


		public:
			/* ライフサイクル。*/
			bool Start()override;
			void Update()override;
			void Render(RenderContext& rc)override;


		private:
			/** キャンバス */
			std::unique_ptr<UICanvas> uiCanvas_;
			/** メイン武器枠 */
			ImageUI* mainWeaponFrame_ = nullptr;
			/** サブ武器枠 */
			ImageUI* subWeaponFrame_ = nullptr;
			/** 残弾数 */
			NumberUI* mainCurrentShotVal_ = nullptr;
			/** 予備弾数 */
			NumberUI* mainResrrveShotVal_ = nullptr;
			/** サブ武器残弾 */
			NumberUI* subCurrentShotVal_ = nullptr;	
			/** メイン武器アイコン */
			ImageUI* MainWeaponIcon_ = nullptr;
			/** サブ武器アイコン */
			ImageUI* SubWeaponIcon_ = nullptr;
			/** 弾丸アイコン */
			ImageUI* bulletICon_ = nullptr;
			/** メイン武器マガジン内弾数 */
			uint8_t mainCurrentShots_ = 0;
			/** 予備弾数 */
			uint16_t mainReserveShots_ = 0;
			/** サブ武器マガジン内弾数 */
			uint8_t subCurrentShots_ = 0;
			/** 装備中のメイン武器 */
			nsWeapon::EnWeaponType equippedMainWeapon_ = nsWeapon::EnWeaponType::Num;
			/** 装備中のサブ武器 */
			nsWeapon::EnWeaponType equippedSubWeapon_ = nsWeapon::EnWeaponType::Num;
			/** 構えている武器種 */
			nsWeapon::EnWeaponSlot aimingWeapon_;

			/** それぞれの武器に対応したアイコン画像のアセットパス */
			std::map<nsWeapon::EnWeaponType, std::string> iconPath_;


		public:
			/**	各数値を設定 */
			/** マガジン内の残弾数を設定 */
			inline void SetCurrentShots(uint8_t currentShots) { mainCurrentShots_ = currentShots; }
			/** 予備弾数を設定 */
			inline void SetReserveShots(uint16_t reserveShots) { mainReserveShots_ = reserveShots; }
			/** サブ武器の残弾数を設定 */
			inline void SetSubCurrentShots(uint8_t currentShots) { subCurrentShots_ = currentShots; }
			/** 装備する武器を変更 */			
			void SetWeaponIcon(nsWeapon::EnWeaponSlot slot, nsWeapon::EnWeaponType type);
			/** 構えている武器種を変更 */
			void SetAimingWeapon(nsWeapon::EnWeaponSlot slot);
		};
	}
}