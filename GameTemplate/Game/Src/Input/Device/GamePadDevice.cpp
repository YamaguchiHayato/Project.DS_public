#include "stdafx.h"
#include "GamePadDevice.h"

namespace
{
	const auto RESET_VALUE_LEFT_X = 0.0f;
	const auto RESET_VALUE_LEFT_Y = 0.0f;
	const auto RESET_VALUE_RIGHT_X = 0.0f;
	const auto RESET_VALUE_RIGHT_Y = 0.0f;
}

namespace nsApp
{
	namespace nsInput
	{
		void GamePadDevice::Update()
		{
			/* 毎フレームいったん未接続に戻し、取れたときだけ値を入れる。*/
			connected_ = false;
			leftStickX_ = RESET_VALUE_LEFT_X;
			leftStickY_ = RESET_VALUE_LEFT_Y;
			rightStickX_ = RESET_VALUE_RIGHT_X;
			rightStickY_ = RESET_VALUE_RIGHT_Y;

			/* エンジンが持っている 0番パッド。無ければ何もしない。*/
			if (g_pad[0] == nullptr)
				return;

			/* ここまで来たら、このフレームはパッドを使える。*/
			connected_ = true;

			/* スティックはエンジン側でデッドゾーン済みの正規化値をそのままキャッシュする。*/
			leftStickX_ = g_pad[0]->GetLStickXF();
			leftStickY_ = g_pad[0]->GetLStickYF();
			rightStickX_ = g_pad[0]->GetRStickXF();
			rightStickY_ = g_pad[0]->GetRStickYF();
		}


		bool GamePadDevice::IsPress(nsK2EngineLow::EnButton button) const
		{
			/* 未接続のフレームで g_pad を叩かない。*/
			if (!connected_ || g_pad[0] == nullptr)
				return false;

			/* g_pad が無い場合は押されていない扱いにする。*/
			return g_pad[0]->IsPress(button);
		}


		bool GamePadDevice::IsTrigger(nsK2EngineLow::EnButton button) const
		{
			/* 未接続のフレームで g_pad を叩かない。*/
			if (!connected_ || g_pad[0] == nullptr)
				return false;

			/* g_pad が無い場合は押されていない扱いにする。*/
			return g_pad[0]->IsTrigger(button);
		}
	}
}