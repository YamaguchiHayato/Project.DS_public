#include "stdafx.h"
//#include "k2EnginePreCompile.h"
#include "Transform.h"

namespace nsApp {
	namespace nsCommon {

		Transform::Transform()
			:position_(Vector3::Zero)
			, localPosition_(Vector3::Zero)
			, scale_(Vector3::One)
			, localScale_(Vector3::One)
			, rotation_(Quaternion::Identity)
			, localRotation_(Quaternion::Identity)
			, rotationMatrix_(Matrix::Identity)
			, worldMatrix_(Matrix::Identity)
			, parent_(nullptr)
		{
			children_.clear();
		}

		Transform::~Transform()
		{
			if (parent_) {
				parent_->RemoveChild(this);
			}
			Release();
		}

		void Transform::UpdateTransform()
		{

			if (parent_) {
				//座標計算
				Matrix localPos;
				localPos.MakeTranslation(localPosition_);

				Matrix pos;
				pos.Multiply(localPos, parent_->worldMatrix_);

				//多分平行移動の部分を取ってるだけ
				position_.x = pos.m[3][0];
				position_.y = pos.m[3][1];
				position_.z = pos.m[3][2];

				//スケール
				scale_.x = localScale_.x * parent_->scale_.x;
				scale_.y = localScale_.y * parent_->scale_.y;
				scale_.z = localScale_.z * parent_->scale_.z;

				//回転
				rotation_ = parent_->rotation_ * localRotation_;

			}
			else
			{
				//ローカルの値をそのままコピー
				position_ = localPosition_;
				scale_ = localScale_;
				rotation_ = localRotation_;
			}

			//回転行列
			rotationMatrix_.MakeRotationFromQuaternion(rotation_);
			//ワールド行列更新
			UpdateWorldMatrix();
		}

		void Transform::UpdateWorldMatrix()
		{
			Matrix scal, pos, world;
			scal.MakeScaling(scale_);
			pos.MakeTranslation(position_);

			world.Multiply(scal, rotationMatrix_);
			worldMatrix_.Multiply(world, pos);

			//子も更新
			for (Transform* child : children_)
			{
				child->UpdateTransform();
			}
		}


		void Transform::Release()
		{
			//イテレータ生成
			std::vector<Transform*>::iterator it = children_.begin();
			//vectorの終わりまで回す
			while (it != children_.end())
			{
				//子トランスフォームからの紐づけを外す
				(*it)->parent_ = nullptr;
				//子トランスフォームへの紐づけを外す
				it = children_.erase(it);
			}
			//念のため？vectorの要素を全削除
			children_.clear();
		}

		void Transform::RemoveChild(Transform* t)
		{
			//イテレータ生成
			std::vector<Transform*>::iterator it = children_.begin();
			//vectorを回す
			while (it != children_.end())
			{
				//イテレータから子トランスフォームのポインタを受け取る
				Transform* child = (*it);
				//受け取った子トランスフォームがしてされた物なら
				if (child == t)
				{
					//紐づけを外す
					child->parent_ = nullptr;
					children_.erase(it);
					//処理を終了
					return;
				}

				//イテレータを進める
				++it;
			}
		}
	}
}