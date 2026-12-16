/**
 * UIBase.h
 *
 * UIの基底クラス
 */
#pragma once
#include "src/Common/Transform.h"



 /** 数列描画の軸位置 */
enum EnPlaceVar {
	enPlaceVar_Right,
	enPlaceVar_Center,
	enPlaceVar_Left
};




namespace nsApp
{
	namespace nsUI
	{
		class UIBase :public Noncopyable
		{
		public:
			/** トランスフォーム */
			nsCommon::Transform transform_;


		public:
			UIBase();
			virtual ~UIBase();


		public:
			virtual bool Start() = 0;
			virtual void Update() = 0;
			virtual void Render(RenderContext& rc) = 0;
		};
		

		/*****************************************/


		/**
		 * 画像を使用するUIの基底クラス
		 */
		class ImageUI :public UIBase
		{
		protected:
			/** 画像 */
			SpriteRender image_;
			/** 画像を描画するか */
			bool isDraw_ = false;


		private:
			using SuperClass = UIBase;


		public:
			ImageUI();
			~ImageUI();


		public:
			bool Start()override;
			void Update()override;
			void Render(RenderContext& rc)override;


		public:
			/** 画像の初期化 */
			void Initialize(const char* assetName, const float width, const float height, const Vector3& position, const Vector3& scale, const Quaternion& rotation);
			/** 画像に色を乗算 */
			inline void SetMulColor(const Vector4& color) { image_.SetMulColor(color); }
			/** 画像の基点を設定 */
			inline void SetPivot(const Vector2& pivot) { image_.SetPivot(pivot); }
			/** 画像をサイズを設定 */
			inline void SetSize(const float width, const float height) { transform_.localScale_ = Vector3(width, height, 0.0f); }
			/** 画像描画のフラグを設定 */
			inline void SetIsDraw(const bool isDraw) { isDraw_ = isDraw; }
			/** 画像描画のフラグを取得 */
			inline bool IsDraw() const { return isDraw_; }
			/** 位置を更新 */
			inline void SetPosition(const Vector3& position) { transform_.localPosition_ = position; }
			/** 回転を更新 */
			inline void SetRotation(const Quaternion& rot) { transform_.localRotation_ = rot; }
			/** 画像の切り抜き範囲（UV）を設定する。*/
			inline void SetSourceRect(float x, float y, float w, float h) { image_.SetSourceRect(x, y, w, h);}
			/** 画像の切り抜き範囲（UV）を取得する。*/
			float GetTextureWidth() const { return static_cast<float>(image_.GetTextureWidth()); }
			/** 画像の切り抜き範囲（UV）を取得する。*/
			float GetTextureHeight() const{ return static_cast<float>(image_.GetTextureHeight()); }
		};


		/*****************************************/

		/**
		 * ゲージUI
		 */
		class GageUI :public ImageUI
		{
		public:
			GageUI() {};
			~GageUI() {};


		public:
			bool Start()override;
			void Update()override;
			void Render(RenderContext& rc)override;


		public:
			/** 画像の横幅を補完率で拡縮 */
			void SetImageScale(const float t) { image_.SetScale(Vector3(t, 1.0f, 1.0f)); }
			/** 位置を更新 */
			inline void SetPosition(const Vector3& position) { transform_.localPosition_ = position; }
		};


		/*****************************************/


		/**
		 * 文字を使用するUIの基底クラス
		 */
		class StringUI :public UIBase
		{
		protected:
			FontRender string_;


		private:
			using SuperClass = UIBase;


		public:
			StringUI();
			~StringUI();


		public:
			bool Start() override;
			void Update() override;
			void Render(RenderContext& rc) override;


		public:
			/** 画像の初期化 */
			void Initialize(const wchar_t* string, const float size, const Vector3& position, const Vector4& color, const Vector2& pivot, const float rotation);

			/** 文字列の更新 */
			inline void UpdateText(const wchar_t* string) { string_.SetText(string); }
		};


		/*****************************************/


		/**
		 * UIを表示するキャンバス
		 */
		class UICanvas :public UIBase
		{
		private:
			using SuperClass = UIBase;

			/** 
			 *画像などのリスト
			 * NOTE: 画像データを部品ごとに格納するリスト
			 */
			std::vector<UIBase*> uiList_;


		public:
			UICanvas();
			~UICanvas();

			bool Start()override;
			void Update()override;
			void Render(RenderContext& rc)override;


		public:
			template <typename T>
			T* CreateUI()
			{
				T* ui = new T();
				ui->transform_.SetParent(&transform_);
				uiList_.push_back(ui);
				return ui;
			}

			void Remove(UIBase* ui);
		};


		/*****************************************/


		/**
		 * 数字を画像で表示するクラス
		 */
		class NumberUI :public UIBase
		{
		protected:
			/** 数字の画像の配列 */
			std::vector<SpriteRender*> numbers_;

		private:
			using SuperClass = UIBase;

			/** 数列描画の軸位置 */
			EnPlaceVar placeVar_ = enPlaceVar_Right;
			/** 描画する基準の位置 */
			Vector3 basePosition_ = Vector3::Zero;
			/** 記憶する数列 */
			uint16_t number_ = 0;
			/** 文字の横幅 */
			float wide_ = 0.0f;
			/** 描画のフラグ */
			bool isDraw_ = true;


		public:
			NumberUI();
			~NumberUI();


		public:
			bool Start()override;
			void Update()override;
			void Render(RenderContext& rc)override;


		public:
			/** 数列の初期化 */
			void Initialize(const char* assetName, const uint16_t drawNumber, const float width, const float height, const Vector3& position, const Vector3& scale, const Quaternion& rotation);
			/** 配置の軸を設定 */
			void SetPlaceVar(const EnPlaceVar placeVar) { placeVar_ = placeVar; }
			/** 数列を更新 */
			void NumberUpdate(const char* assetName, const uint16_t drawNumber, const float width, const float height);
			/** 色を設定 */
			inline void SetColor(const Vector4& color) { for (auto* number : numbers_)number->SetMulColor(color); }
			/** 位置を更新 */
			inline void SetPosition(const Vector3& pos) { transform_.localPosition_ = pos; }
			/** 指定した桁の数字をとる */
			uint8_t GetNumberOfDigits(const uint16_t number, const uint8_t digit);
			/** 描画 */
			inline void SetDraw(const bool draw) { isDraw_ = draw; }
		};
	}
}


