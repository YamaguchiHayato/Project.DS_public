#pragma once


namespace nsApp
{
	namespace nsUI
	{
		class UICanvas;
		class ImageUI;
		class NumberUI;


		/**
		 * @file HPBar.h
		 * @author Nagami rin
		 * @date 2026/11/2
		 */
		class HPBar : public IGameObject
		{
		public:
			/* ライフサイクル。*/
			bool Start()override;
			void Update()override;
			void Render(RenderContext& rc)override;


		public:
			HPBar();
			~HPBar();


		private:
			/** キャンバス */
			std::unique_ptr<UICanvas> uiCanvas_;
			/** HPバーの本体 */
			ImageUI* HPBar_ = nullptr;
			/** HPバー枠 */
			ImageUI* frame_ = nullptr;
			/** HP数値 */
			NumberUI* hpValue_ = nullptr;
			/** 最大HP */
			uint8_t maxHP_ = 0;
			/** 現在のHP */
			uint8_t currentHP_ = 0;


		public:
			/**	各数値を設定 */
			/** 現在のHPを設定 */
			inline void SetCurrentHP(uint8_t currentHP) { currentHP_ = currentHP; }
			/** 最大HPを設定 */
			inline void SetMaxHP(uint8_t maxHP) { maxHP_ = maxHP; }
		};
	}
}