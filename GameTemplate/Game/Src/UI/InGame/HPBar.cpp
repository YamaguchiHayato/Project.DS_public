#include "stdafx.h"
#include "HPBar.h"
#include "src/UI/InGame/UIBase.h"


namespace {
	constexpr float YELLOW_RATE = 0.5f;         //バーを黄色にする割合
	constexpr float RAD_RATE = 0.25f;            //バーを赤色にする割合
	constexpr float NUMBER_WIDE_SIZE = 18.0f;           //HP数値の横サイズ
	constexpr float NUMBER_VERTICAL_SIZE = 32.0f;           //HP数値の縦サイズ
	constexpr float BAR_WIDE_SIZE = 645.0f;         //HPバーの横サイズ
	constexpr float BAR_VERTICAL_SIZE = 33.0f;          //HPバーの縦サイズ
	constexpr float GREEN_CROSS_SIZE = 33.0f;          //緑十字のサイズ


	const Vector2 BAR_PIVOT = Vector2{ 0.0f,0.5f };         //HPバーの基点

	const Vector3 RATE_POSITION = Vector3{ -760.0f, -410.0f, 0.0f };          //HP数値を表示する位置
	const Vector3 BAR_POSITION = Vector3{ -900.0f, -456.0f, 0.0f };             //HPバーを表示する位置
	const Vector3 CROSS_POSITION = Vector3{ -860.0f, -410.0f, 0.0f };             //緑十字を表示する位置

	const Vector4 RATE_COLOR = Vector4{ 0.0f, 0.7f, 0.0f, 1.0f };           //HP数値の色
	const Vector4 BAR_COLOR = Vector4{ 0.0f, 0.7f, 0.0f, 1.0f };            //通常時のHPバーの色
	const Vector4 BAR_RED_COLOR = Vector4{ 0.7f, 0.2f, 0.2f, 1.0f };            //わずかな場合のHPバーの色
	const Vector4 BAR_YELLOW_COLOR = Vector4{ 0.7f, 0.7f, 0.1f, 1.0f };         //低下時のHPバーの色
	const Vector4 BAR_BACK_COLLORE = Vector4{ 0.1f,0.1f,0.1f,0.6f };			//バーの背景色
}


namespace nsApp
{
	namespace nsUI
	{
		HPBar::HPBar()
		{

		}


		HPBar::~HPBar()
		{

		}


		bool HPBar::Start()
		{
			//キャンバスを生成
			uiCanvas_ = std::make_unique<UICanvas>();
			uiCanvas_->transform_.localPosition_ = Vector3(0.0f, 0.0f, 0.0f);
			
			//HPバーの背景を生成
			auto* back = uiCanvas_->CreateUI<ImageUI>();
			back->Initialize("Assets/image/UI/HPBar/HPBarBack.dds", BAR_WIDE_SIZE, BAR_VERTICAL_SIZE, BAR_POSITION, Vector3::One, Quaternion::Identity);
			back->SetMulColor(BAR_BACK_COLLORE);
			back->SetPivot(BAR_PIVOT);

			//HPバーの本体を生成
			HPBar_ = uiCanvas_->CreateUI<ImageUI>();
			HPBar_->Initialize("Assets/image/UI/HPBar/HPBar.dds", BAR_WIDE_SIZE, BAR_VERTICAL_SIZE, BAR_POSITION, Vector3::One, Quaternion::Identity);
			HPBar_->SetPivot(BAR_PIVOT);
			HPBar_->SetMulColor(BAR_COLOR);

			//HPバーの枠を生成
			frame_ = uiCanvas_->CreateUI<ImageUI>();
			frame_->Initialize("Assets/image/UI/HPBar/HPBarFrame.dds", BAR_WIDE_SIZE, BAR_VERTICAL_SIZE, BAR_POSITION, Vector3::One, Quaternion::Identity);
			frame_->SetPivot(BAR_PIVOT);
			
			//緑十字を生成
			auto* cross = uiCanvas_->CreateUI<ImageUI>();
			cross->Initialize("Assets/image/UI/HPBar/GreenCross.dds", GREEN_CROSS_SIZE, GREEN_CROSS_SIZE, CROSS_POSITION, Vector3::One, Quaternion::Identity);
			
			//HP数値を生成
			hpValue_ = uiCanvas_->CreateUI<NumberUI>();
			hpValue_->Initialize("Assets/image/UI/Numbers/Classic/UI", 0, NUMBER_WIDE_SIZE, NUMBER_VERTICAL_SIZE, RATE_POSITION, Vector3::One, Quaternion::Identity);
			hpValue_->SetColor(RATE_COLOR);

			uiCanvas_->Update();

			return true;
		}


		void HPBar::Update()
		{
			//HPバーのサイズを更新
			const float hp = static_cast<float>(currentHP_);
			const float maxHp = static_cast<float>(maxHP_);

			const float wightScale = hp / maxHp;
			HPBar_->SetSize(wightScale, 1.0f);

			//HPバーの色を変える
			const float rate = hp / maxHp;
			if (rate <= RAD_RATE) HPBar_->SetMulColor(BAR_RED_COLOR);
			else if (rate <= YELLOW_RATE) HPBar_->SetMulColor(BAR_YELLOW_COLOR);
			else if (rate >= YELLOW_RATE) HPBar_->SetMulColor(BAR_COLOR);

			//HP数値を更新
			hpValue_->NumberUpdate("Assets/image/UI/Numbers/Classic/", static_cast<uint8_t>(rate * 100), NUMBER_WIDE_SIZE, NUMBER_VERTICAL_SIZE);
			hpValue_->SetColor(RATE_COLOR);

			uiCanvas_->Update();
		}


		void HPBar::Render(RenderContext& rc)
		{
			uiCanvas_->Render(rc);
		}
	}
}