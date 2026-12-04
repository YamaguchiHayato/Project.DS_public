#pragma once
#include "IInputTrigger.h"
#include "Src/Input/Context/ActionMapping.h"  
#include <memory>


namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   HoldTrigger.h
		 * @brief  指定秒以上押し続けているあいだ成立する判定。
		 * @details メディキットのように「長押ししているあいだ効果が続く」用途を想定する。
		 *          離すと経過時間を捨て、再び押し始めから数え直す。
		 *          「閾値到達の1フレームだけ true」ではなく、到達後は押している間 true。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class HoldTrigger : public IInputTrigger
		{
		public:
			/* コンストラクタとデストラクタ。*/
			explicit HoldTrigger(float holdSeconds = DEFAULT_HOLD_SECONDS);
			virtual ~HoldTrigger() = default;


		public:
			/**
			 * @brief 長押し判定を1フレーム進める。
			 * @param isPress    いま押されているか。
			 * @param deltaTime このフレームの経過秒。押しているときだけ加算する。
			 * @return 累積秒が holdSeconds_ 以上、かつまだ押しているなら true。
			 */
			bool Update(bool isPress, float deltaTime) override;

			/**
			 * @brief 累積秒を捨て、未成立に戻す。
			 */
			void Reset() override;

			/**
			 * @brief 
			 * @param mapping 
			 * @return 
			 */
			static std::unique_ptr<IInputTrigger> Create(const ActionMapping& mapping);

			/**
			 * @brief 必要長押し秒を返す。
			 */
			inline float GetHoldSeconds() const 
			{
				return holdSeconds_; 
			}

			/**
			 * @brief 必要長押し秒を差し替える。
			 * @param seconds 0 以下にすると、押した直後から成立しやすくなる。
			 */
			inline void SetHoldSeconds(float seconds) 
			{
				holdSeconds_ = seconds; 
			}


		public:
			static constexpr float DEFAULT_HOLD_SECONDS = 1.0f; //! 既定の長押し秒。ステータス表から上書きしてよい。
			static constexpr float MIN_ELAPSED = 0.0f; //! 累積時間の初期値／リセット値。


		private:
			float holdSeconds_ = DEFAULT_HOLD_SECONDS; //! 成立に必要な秒。
			float elapsed_ = MIN_ELAPSED; //! 押し続けている累積秒。
		};
	}
}