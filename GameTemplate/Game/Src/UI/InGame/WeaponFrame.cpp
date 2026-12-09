#include "stdafx.h"
#include "WeaponFrame.h"
#include "Src/System/GamePause.h"
#include "src/UI/InGame/UIBase.h"
#include "Weapon.h"


namespace
{
	constexpr float MAIN_FRAME_WIDTH = 420.0f;	//メイン武器の枠の幅
	constexpr float MAIN_FRAME_HEIGHT = 130.0f;	//メイン武器の枠の高さ
	constexpr float SUB_FRAME_WIDTH = 420.0f;	//サブ武器の枠の幅
	constexpr float SUB_FRAME_HEIGHT = 68.0f;	//サブ武器の枠の高さ
	constexpr float MAIN_ICON_WIDTH = 249.0f;	//メイン武器アイコンの幅
	constexpr float MAIN_ICON_HEIGHT = 91.0f;	//メイン武器アイコンの高さ
	constexpr float SUB_ICON_WIDTH = 153.0f;	//サブ武器アイコンの幅
	constexpr float SUB_ICON_HEIGHT = 56.0f;	//サブ武器アイコンの高さ
	constexpr float MAIN_CURRENT_SHOT_WIDTH = 20.0f;	//メイン武器のマガジン内残弾数の幅
	constexpr float MAIN_CURRENT_SHOT_HEIGHT = 40.0f;	//メイン武器のマガジン内残弾数の高さ
	constexpr float MAIN_RESERVE_SHOT_WIDTH = 15.0f;	//メイン武器の予備弾数の幅
	constexpr float MAIN_RESERVE_SHOT_HEIGHT = 30.0f;	//メイン武器の予備弾数の高さ
	constexpr float SUB_CURRENT_SHOT_WIDTH = 17.0f;	//サブ武器のマガジン内残弾数の幅
	constexpr float SUB_CURRENT_SHOT_HEIGHT = 35.0f;	//サブ武器のマガジン内残弾数の高さ

	const Vector3 MAIN_WEAPON_POSITION = Vector3{ 650.0f, -309.0f, 0.0f };	//メイン武器の枠の位置
	const Vector3 SUB_WEAPON_POSITION = Vector3{ 650.0f, -408.0f, 0.0f };		//サブ武器の枠の位置
	const Vector3 MAIN_WEAPON_ICON_POSITION = Vector3{ 716.0f, -310.0f, 0.0f };	//メイン武器のアイコンの位置
	const Vector3 SUB_WEAPON_ICON_POSITION = Vector3{ 739.0f, -408.0f, 0.0f };	//サブ武器のアイコンの位置
	const Vector3 MAIN_CURRENT_SHOT_POSITION = Vector3{ 511.0f, -332.0f, 0.0f };	//メイン武器のマガジン内残弾数の位置
	const Vector3 MAIN_RESERVE_SHOT_POSITION = Vector3{ 559.0f, -287.0f, 0.0f };	//メイン武器の予備弾数の位置
	const Vector3 SUB_CURRENT_SHOT_POSITION = Vector3{ 511.0f, -415.0f, 0.0f };	//サブ武器のマガジン内残弾数の位置

	const Vector4 GREEN_COLOR = Vector4(0.0f, 1.0f, 0.0f, 1.0f);			//アイコンの枠の色（緑）
	const Vector4 DEFAULT_COLOR = Vector4(1.0f, 1.0f, 1.0f, 1.0f);			//アイコンの枠の色（デフォルト）
}


namespace nsApp
{
	namespace nsUI
	{
		WeaponFrame::WeaponFrame()
		{
			//各武器のアイコンのアセットパスを登録
			iconPath_.emplace(nsWeapon::EnWeaponType::Handgun, "Assets/image/UI/WeaponFrame/GZ75.dds");
			iconPath_.emplace(nsWeapon::EnWeaponType::AssaultRifle, "Assets/image/UI/WeaponFrame/AK-47.dds");
			iconPath_.emplace(nsWeapon::EnWeaponType::CombatRifle, "Assets/image/UI/WeaponFrame/M4A1.dds");
			iconPath_.emplace(nsWeapon::EnWeaponType::DualHandgun, "Assets/image/UI/WeaponFrame/GZ75.dds");
			iconPath_.emplace(nsWeapon::EnWeaponType::HuntingRifle, "Assets/image/UI/WeaponFrame/L86A2.dds");
			iconPath_.emplace(nsWeapon::EnWeaponType::Magnum, "Assets/image/UI/WeaponFrame/M&P R8.dds");
			iconPath_.emplace(nsWeapon::EnWeaponType::PumpShotgun, "Assets/image/UI/WeaponFrame/GZ75.dds");
			iconPath_.emplace(nsWeapon::EnWeaponType::SMG, "Assets/image/UI/WeaponFrame/G36.dds");
		}


		WeaponFrame::~WeaponFrame()
		{

		}


		bool WeaponFrame::Start()
		{
			//キャンバスを生成
			uiCanvas_ = std::make_unique<UICanvas>();
			uiCanvas_->transform_.localPosition_ = Vector3(0.0f, 0.0f, 0.0f);

			//メイン武器背景
			auto* mainBack = uiCanvas_->CreateUI<ImageUI>();
			mainBack->Initialize("Assets/image/UI/WeaponFrame/MainWeaponBack.dds", MAIN_FRAME_WIDTH, MAIN_FRAME_HEIGHT, MAIN_WEAPON_POSITION, Vector3::One, Quaternion::Identity);

			//サブ武器背景
			auto* subBack = uiCanvas_->CreateUI<ImageUI>();
			subBack->Initialize("Assets/image/UI/WeaponFrame/SubWeaponBack.dds", SUB_FRAME_WIDTH, SUB_FRAME_HEIGHT, SUB_WEAPON_POSITION, Vector3::One, Quaternion::Identity);

			//メイン武器枠
			mainWeaponFrame_ = uiCanvas_->CreateUI<ImageUI>();
			mainWeaponFrame_->Initialize("Assets/image/UI/WeaponFrame/MainWeaponFrame.dds", MAIN_FRAME_WIDTH, MAIN_FRAME_HEIGHT, MAIN_WEAPON_POSITION, Vector3::One, Quaternion::Identity);

			//サブ武器枠
			subWeaponFrame_ = uiCanvas_->CreateUI<ImageUI>();
			subWeaponFrame_->Initialize("Assets/image/UI/WeaponFrame/SubWeaponFrame.dds", SUB_FRAME_WIDTH, SUB_FRAME_HEIGHT, SUB_WEAPON_POSITION, Vector3::One, Quaternion::Identity);

			//メイン武器アイコン（初期は実在テクスチャで初期化し、通知が来るまで非表示）
			MainWeaponIcon_ = uiCanvas_->CreateUI<ImageUI>();
			MainWeaponIcon_->Initialize("Assets/image/UI/WeaponFrame/AK-47.dds", MAIN_ICON_WIDTH, MAIN_ICON_HEIGHT, MAIN_WEAPON_ICON_POSITION, Vector3::One, Quaternion::Identity);
			MainWeaponIcon_->SetIsDraw(false);

			//サブ武器アイコン
			SubWeaponIcon_ = uiCanvas_->CreateUI<ImageUI>();
			SubWeaponIcon_->Initialize("Assets/image/UI/WeaponFrame/GZ75.dds", SUB_ICON_WIDTH, SUB_ICON_HEIGHT, SUB_WEAPON_ICON_POSITION, Vector3::One, Quaternion::Identity);
			SubWeaponIcon_->SetIsDraw(false);

			//メイン武器マガジン内弾数
			mainCurrentShotVal_ = uiCanvas_->CreateUI<NumberUI>();
			mainCurrentShotVal_->Initialize("Assets/image/UI/Numbers/Classic", 0, MAIN_CURRENT_SHOT_WIDTH, MAIN_CURRENT_SHOT_HEIGHT, MAIN_CURRENT_SHOT_POSITION, Vector3::One, Quaternion::Identity);
			mainCurrentShotVal_->SetColor(DEFAULT_COLOR);

			//メイン武器予備弾数
			mainResrrveShotVal_ = uiCanvas_->CreateUI<NumberUI>();
			mainResrrveShotVal_->Initialize("Assets/image/UI/Numbers/Classic", 0, MAIN_RESERVE_SHOT_WIDTH, MAIN_RESERVE_SHOT_HEIGHT, MAIN_RESERVE_SHOT_POSITION, Vector3::One, Quaternion::Identity);
			mainResrrveShotVal_->SetColor(DEFAULT_COLOR);

			//サブ武器マガジン内弾数
			subCurrentShotVal_ = uiCanvas_->CreateUI<NumberUI>();
			subCurrentShotVal_->Initialize("Assets/image/UI/Numbers/Classic", 0, SUB_CURRENT_SHOT_WIDTH, SUB_CURRENT_SHOT_HEIGHT, SUB_CURRENT_SHOT_POSITION, Vector3::One, Quaternion::Identity);
			subCurrentShotVal_->SetColor(DEFAULT_COLOR);

			return true;
		}


		void WeaponFrame::Update()
		{
			//マガジン内残弾数更新
			mainCurrentShotVal_->NumberUpdate("Assets/image/UI/Numbers/Classic", mainCurrentShots_, MAIN_CURRENT_SHOT_WIDTH, MAIN_CURRENT_SHOT_HEIGHT);
			//予備弾数更新
			mainResrrveShotVal_->NumberUpdate("Assets/image/UI/Numbers/Classic", mainReserveShots_, MAIN_RESERVE_SHOT_WIDTH, MAIN_RESERVE_SHOT_HEIGHT);
			//サブ武器マガジン内残弾数更新
			subCurrentShotVal_->NumberUpdate("Assets/image/UI/Numbers/Classic", subCurrentShots_, SUB_CURRENT_SHOT_WIDTH, SUB_CURRENT_SHOT_HEIGHT);

			uiCanvas_->Update();
		}


		void WeaponFrame::SetWeaponIcon(nsWeapon::EnWeaponSlot slot, nsWeapon::EnWeaponType type)
		{
			//スロットに応じた装備変数とアイコンUIを取得
			nsWeapon::EnWeaponType* equippedWeapon = nullptr;
			ImageUI* weaponIcon = nullptr;
			if (slot == nsWeapon::EnWeaponSlot::Main) {
				equippedWeapon = &equippedMainWeapon_;
				weaponIcon = MainWeaponIcon_;
			}
			else if (slot == nsWeapon::EnWeaponSlot::Sub) {
				equippedWeapon = &equippedSubWeapon_;
				weaponIcon = SubWeaponIcon_;
			}
			else {
				return;
			}

			//アイコンUI未生成なら更新しない
			if (weaponIcon == nullptr)
				return;

			//同じ武器なら再初期化を避ける
			if (*equippedWeapon == type)
				return;
			*equippedWeapon = type;

			//空枠(Num)ならアイコンを隠す
			if (type == nsWeapon::EnWeaponType::Num) {
				weaponIcon->SetIsDraw(false);
				return;
			}

			//対応するアイコン画像パスを検索
			const auto icon = iconPath_.find(type);
			if (icon == iconPath_.end())
				return;

			//武器のアイコンを変更
			if (slot == nsWeapon::EnWeaponSlot::Main) {
				MainWeaponIcon_->Initialize(icon->second.c_str(), MAIN_ICON_WIDTH, MAIN_ICON_HEIGHT, MAIN_WEAPON_ICON_POSITION, Vector3::One, Quaternion::Identity);
				MainWeaponIcon_->SetIsDraw(true);
			}
			else if (slot == nsWeapon::EnWeaponSlot::Sub) {
				SubWeaponIcon_->Initialize(icon->second.c_str(), SUB_ICON_WIDTH, SUB_ICON_HEIGHT, SUB_WEAPON_ICON_POSITION, Vector3::One, Quaternion::Identity);
				SubWeaponIcon_->SetIsDraw(true);
			}
		}


		void WeaponFrame::SetAimingWeapon(nsWeapon::EnWeaponSlot slot)
		{
			if (mainWeaponFrame_ == nullptr || subWeaponFrame_ == nullptr ||
				MainWeaponIcon_ == nullptr || SubWeaponIcon_ == nullptr)
			{
				return;
			}

			//装備した装備に応じて変色する枠を変える
			if (slot == nsWeapon::EnWeaponSlot::Main) {
				mainWeaponFrame_->SetMulColor(GREEN_COLOR);
				subWeaponFrame_->SetMulColor(DEFAULT_COLOR);
				MainWeaponIcon_->SetMulColor(GREEN_COLOR);
				SubWeaponIcon_->SetMulColor(DEFAULT_COLOR);
			}
			else if (slot == nsWeapon::EnWeaponSlot::Sub) {
				subWeaponFrame_->SetMulColor(GREEN_COLOR);
				mainWeaponFrame_->SetMulColor(DEFAULT_COLOR);
				SubWeaponIcon_->SetMulColor(GREEN_COLOR);
				MainWeaponIcon_->SetMulColor(DEFAULT_COLOR);
			}
		}


		void WeaponFrame::WeaponFrame::Render(RenderContext& rc)
		{
			if (!nsSystem::IsCinematicActive())
				uiCanvas_->Render(rc);
		}
	}
}
