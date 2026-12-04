#pragma once
#include "IInputTrigger.h"
#include "Src/Input/Context/ActionMapping.h"
#include <memory>

namespace nsApp
{
	namespace nsInput
	{
		/**
		 * @file   PressedTrigger.h
		 * @brief  押した瞬間だけ成立する判定。
		 * @details 単発射撃・リロード・メニュー決定など、エッジが欲しい操作に使う。
		 *          押しっぱなしのフレームでは false。離してから再度押すとまた true。
		 * @author Yamaguchi Hayato
		 * @date   2026/11/20: 新規作成日。
		 */
		class PressedTrigger : public IInputTrigger
		{
		public:
			/* コンストラクタとデストラクタ。*/
			PressedTrigger() = default;
			virtual ~PressedTrigger() = default;


		public:
			/**
			 * @brief 前回は離れていて今回押されたときだけ true。
			 * @param isPress    いま押されているか。
			 * @param deltaTime 未使用。
			 * @return 押した瞬間なら true。
			 */
			bool Update(bool isPress, float deltaTime) override;

			/**
			 * @brief 前フレーム押下フラグを捨てる。
			 * @details ポーズ解除直後に、押しっぱなしを「今押した」と誤らないために必要。
			 */
			void Reset() override;

			/**
			 * @brief PressedTrigger を生成する。
			 * @param mapping 未使用。表の関数ポインタ型を揃えるための引数。
			 */
			inline static std::unique_ptr<IInputTrigger> Create(const ActionMapping& /*mapping*/)
			{
				return std::make_unique<PressedTrigger>();
			}



		private:
			bool wasPress_ = false; //! 前フレームで押されていたか。
		};
	}
}