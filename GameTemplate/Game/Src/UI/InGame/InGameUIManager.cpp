/**
 * InGameUIManager.cpp
 *
 * インゲーム中のUIを管理するクラス
 */
#include "stdafx.h"
#include "InGameUIManager.h"
#include "src/UI/InGame/HPBar.h"
#include "src/UI/InGame/WeaponFrame.h"


namespace nsApp
{
    namespace nsUI
    {
        InGameUIManager* InGameUIManager::instance_ = nullptr;


        InGameUIManager::InGameUIManager()
        {
			hpBar_ = NewGO<HPBar>(0, "HPBar");          //HPバー
            weaponFrame_ = NewGO<WeaponFrame>(0, "WeaponFrame");  //武器枠 
        }


        InGameUIManager::~InGameUIManager()
        {
            //各UIを削除
            DeleteGO(hpBar_);
			DeleteGO(weaponFrame_);
        }


        void InGameUIManager::Update()
        {
            //通知から伝えられた情報を各クラスに設定していく

            for (auto* notify : notifyList_)
            {
                switch (notify->notifyType_)
                {
                //プレイヤーHPバー
                case enNotifiType_HPBar:
                {
                    const auto* hpBarNotify = static_cast<const HPBarNotify*>(notify);

					hpBar_->SetMaxHP(hpBarNotify->prayerMaxHP_);        //最大HPを設定
					hpBar_->SetCurrentHP(hpBarNotify->prayerHP_);       //現在HPを設定

                    break;
                }

				//武器枠
				case enNotifiType_WeaponFrame:
				{
					auto* weaponFrameNotify = static_cast<WeaponFrameNotify*>(notify);

					//武器枠に情報を設定
					weaponFrame_->SetCurrentShots(weaponFrameNotify->mainCurrentShots_);
					weaponFrame_->SetReserveShots(weaponFrameNotify->mainReserveShots_);
                    weaponFrame_->SetSubCurrentShots(weaponFrameNotify->subCurrentShots_);

                    //装備、構えている装備に変更があるか確認
					if (weaponFrameNotify->changeMainWeapon_ != weaponFrameNotify->equippedMainWeapon_) {
                        weaponFrame_->SetWeaponIcon(nsWeapon::EnWeaponSlot::Main, weaponFrameNotify->changeMainWeapon_);
                        weaponFrameNotify->changeMainWeapon_ = weaponFrameNotify->equippedMainWeapon_;
					}
					if (weaponFrameNotify->changeSubWeapon_ != weaponFrameNotify->equippedSubWeapon_) {
                        weaponFrame_->SetWeaponIcon(nsWeapon::EnWeaponSlot::Sub, weaponFrameNotify->changeSubWeapon_);
                        weaponFrameNotify->changeSubWeapon_ = weaponFrameNotify->equippedSubWeapon_;
					}
					if (weaponFrameNotify->changeAimingWeapon_ != weaponFrameNotify->aimingWeapon_) {
                        weaponFrame_->SetAimingWeapon(weaponFrameNotify->changeAimingWeapon_);
                        weaponFrameNotify->changeAimingWeapon_ = weaponFrameNotify->aimingWeapon_;
					}
					break;
				}

                //例外
                default:
                {
                    K2_ASSERT(false, "追加されてません");
                    break;
                }
                }
                // 通知処理終わったので削除
                delete notify;
                notify = nullptr;
            }

            //通知リスト削除
            notifyList_.clear();
        }
    }
}