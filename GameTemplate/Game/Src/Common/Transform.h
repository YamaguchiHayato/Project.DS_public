#pragma once

namespace nsApp {
	namespace nsCommon {

		class Transform : public Noncopyable
		{
			//public関数
		public:
			Transform();
			~Transform();

			//更新処理
			void UpdateTransform();
			//ワールド行列更新、UpdateTransformの方で呼ばれるので呼び出す必要なし
			void UpdateWorldMatrix();

			//全ての子トランスフォームとの紐づけを外す
			void Release();

			//特定の子トランスフォームとの紐づけを外す
			void RemoveChild(Transform* t);

			//親トランスフォームを設定
			void SetParent(Transform* p)
			{
				parent_ = p;
				parent_->children_.push_back(this);
			}

			//親の位置を取得
			inline const Vector3 GetParentPosition() const { return parent_->localPosition_; }

			//public変数
		public:
			//自身のパラメータ
			Vector3 localPosition_;
			Quaternion localRotation_;
			Vector3 localScale_;

			//親トランスフォームを考慮したパラメータ
			Vector3 position_;
			Quaternion rotation_;
			Vector3 scale_;

			//private変数
			//基本的に関数以外から弄る必要なし
		private:

			Matrix rotationMatrix_;
			Matrix worldMatrix_;

			Transform* parent_;
			std::vector<Transform*> children_;
		};
	}
}