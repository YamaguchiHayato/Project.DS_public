/**
 * UIBase.cpp
 *
 * UIの基底クラス
 */
#include "stdafx.h"
#include "UIBase.h"
#include "src/Common/Transform.h"


namespace
{
    constexpr float NUMBER_SPACE = 10.0f;           //数列UIの文字間
    constexpr uint8_t ASSET_NUMBER_POSITION = 5;            //数字アセットの数字の位置
}


namespace nsApp
{
    namespace nsUI
    {
        UIBase::UIBase()
        {
        }

        
        UIBase::~UIBase()
        {
        }

       
        bool UIBase::Start()
        {
            return true;
        }

        
        void UIBase::Update()
        {
            transform_.UpdateTransform();
        }

        
        void UIBase::Render(RenderContext& rc)
        {
        }


        /*****************************************/


        ImageUI::ImageUI()
        {
            //最初は描画させる
            isDraw_ = true;
        }


        ImageUI::~ImageUI()
        {

        }


        bool ImageUI::Start()
        {
            return true;
        }


        void ImageUI::Update()
        {
            SuperClass::Update();

            //画像更新
            image_.SetPosition(transform_.position_);
            image_.SetScale(transform_.scale_);
            image_.SetRotation(transform_.rotation_);
            image_.Update();
        }


        void ImageUI::Render(RenderContext& rc)
        {
            if (isDraw_) image_.Draw(rc);
        }


        void ImageUI::Initialize(const char* assetName, const float width, const float height, const Vector3& position, const Vector3& scale, const Quaternion& rotation)
        {
            //更新
            transform_.localPosition_ = position;
            transform_.localScale_ = scale;
            transform_.localRotation_ = rotation;

            //初期化
            image_.Init(assetName, width, height);
            image_.SetPosition(position);
            image_.SetScale(scale);
            image_.SetRotation(rotation);
            image_.Update();
        }


        /*****************************************/


        StringUI::StringUI()
        {

        }


        StringUI::~StringUI()
        {

        }


        bool StringUI::Start()
        {
            return true;
        }


        void StringUI::Update()
        {
            SuperClass::Update();

            string_.SetPosition(transform_.position_);
        }


        void StringUI::Render(RenderContext& rc)
        {
            string_.Draw(rc);
        }


        void StringUI::Initialize(const wchar_t* string, const float size, const Vector3& position, const Vector4& color, const Vector2& pivot, const float rotation) 
        {
            transform_.localPosition_ = position;

            //初期化
            string_.SetText(string);
            string_.SetScale(size);
            string_.SetPosition(position);
            string_.SetColor(color);
            string_.SetPivot(pivot);            
        }


        /*****************************************/


        UICanvas::UICanvas()
        {

        }


        UICanvas::~UICanvas()
        {
            //各UIを削除
            for (auto* ui : uiList_)
            {
                delete ui;
            }
            uiList_.clear();
        }


        bool UICanvas::Start()
        {
            return true;
        }


        void UICanvas::Update()
        {
            transform_.UpdateTransform();

            //各UIを更新
            for (auto* ui : uiList_) {
                ui->Update();
            }
        }


        void UICanvas::Render(RenderContext& rc)
        {
            //各UIを描画
            for (auto* ui : uiList_) {
                ui->Render(rc);
            }
        }


        void UICanvas::Remove(UIBase* ui)
        {
			// uiをリストから削除
            auto it = std::find(uiList_.begin(), uiList_.end(), ui);
            if (it != uiList_.end()) {
                uiList_.erase(it);
			}
            delete ui;
        }




        /*****************************************/


        NumberUI::NumberUI()
        {
        }


        NumberUI::~NumberUI()
        {
        }


        bool NumberUI::Start()
        {
            return true;
        }


        void NumberUI::Update()
        {
            SuperClass::Update();

            //数字を更新
            for (int i = 0; i < numbers_.size();++i) {
                auto* number = numbers_[i];
                //文字間を考慮する
                float pos = (i - 1) * wide_ + NUMBER_SPACE;

                number->SetPosition(basePosition_ + Vector3(-pos, 0.0f, 0.0f));
                number->SetScale(transform_.scale_);
                number->SetRotation(transform_.rotation_);
                number->Update();
            }

            ////選択した軸に合うように位置を調整
            const float allNumWide = numbers_.size() * wide_;     //文字の横サイズ合計
            const float aiiSpaceWide = (numbers_.size() - 1) * NUMBER_SPACE;//文字間の横サイズ合計
            const float adjustXPos = allNumWide + aiiSpaceWide;   //横位置の調整値

            switch (placeVar_) {

            case enPlaceVar_Left:
            {
                SetPosition(basePosition_ + Vector3(adjustXPos, 0.0f, 0.0f));

                break;
            }

            case enPlaceVar_Center:
            {
                break;
            }
            }
        }


        void NumberUI::Render(RenderContext& rc)
        {
            if (!isDraw_) return;

            for (auto* number : numbers_) {
                number->Draw(rc);
            }
        }


        void NumberUI::Initialize(const char* assetName, const uint16_t drawNumber, const float width, const float height, const Vector3& position, const Vector3& scale, const Quaternion& rotation)
        {
            //親の（キャンバス）位置を取得
            basePosition_ = transform_.GetParentPosition();

            basePosition_ += position;
            transform_.localPosition_ = position;
            transform_.localRotation_ = rotation;
            transform_.localScale_ = scale;

            number_ = drawNumber;
           
            //桁数を調べる
            uint8_t digit = 0; 
            uint16_t num = 1;
            while(true){
                if (static_cast<float>(drawNumber / num) >= 1.0f) digit++;
                else break;
                num *= 10;
            }

            //桁数が0の場合
            if (digit == 0) digit = 1;

            numbers_.resize(digit);

            for (int i = 0; i < numbers_.size(); ++i) {
                std::string path = std::string(assetName) + "/0.DDS";
                path[path.size() - ASSET_NUMBER_POSITION] = '0' + GetNumberOfDigits(drawNumber, digit);

                numbers_[i] = new SpriteRender();
                numbers_[i]->Init(path.c_str(), width, height);
                numbers_[i]->SetPosition(position + Vector3(width * (digit - 1), 0.0f, 0.0f));
                numbers_[i]->SetScale(scale);
                numbers_[i]->SetRotation(rotation);
            }

            wide_ = width;
        }


        void NumberUI::NumberUpdate(const char* assetName, const uint16_t drawNumber, const float width, const float height)
        {
            if (number_ == drawNumber) return;

            number_ = drawNumber;
            uint8_t digit = 0;
            uint16_t num = 1;
            if (drawNumber == 0)digit = 1;

            while (true) {
                if (static_cast<float>(drawNumber / num) >= 1.0f)digit++;
                else break;
                num *= 10;
            }

            while (numbers_.size() < digit) {
                numbers_.push_back(new SpriteRender);
            }
            while (numbers_.size() > digit) {
                numbers_.pop_back();
            }

            uint8_t currentDigit = 1;
            for (auto* number : numbers_) {
                if (number == nullptr) {
                    number = new SpriteRender();
                }
                std::string path = std::string(assetName) + "/0.DDS";
                path[path.size() - ASSET_NUMBER_POSITION] = '0' + GetNumberOfDigits(drawNumber, currentDigit);
                
                currentDigit++;

                number->Init(path.c_str(), width, height);
            }

            wide_ = width;
        }


        uint8_t NumberUI::GetNumberOfDigits(const uint16_t number, const uint8_t digit)
        {
            return (number / static_cast<int>(pow(10, digit - 1))) % 10;
        }
}
}