#include "stdafx.h"
#include "PadConfigStore.h"
#include "Src/Input/CursorLocker/InputMapper.h"
#include "tsv/TSVTable.h"
#include <fstream>
#include <cstring>

namespace nsApp
{
	namespace nsInput
	{
		namespace
		{
			const char* TSV_PATH = "Assets/data/padConfig.tsv"; //! パッド割当の保存先。

			struct ActionName
			{
				EnAction action;
				const char* name;
			};

			/* PadConfig で付け替える操作（名前は keyConfig.tsv に合わせる）。*/
			const ActionName ACTION_NAMES[] =
			{
				{ EnAction::Light,			"light" },
				{ EnAction::Ads,			"ads" },
				{ EnAction::QuickItem,		"quickItem" },
				{ EnAction::CurrentWeapon,	"currentWeapon" },
				{ EnAction::NextWeapon,		"nextWeapon" },
				{ EnAction::Heal,			"heal" },
				{ EnAction::Sprint,			"sprint" },
				{ EnAction::Pause,			"pause" },
				{ EnAction::Fire,			"fire" },
				{ EnAction::Shove,			"shove" },
				{ EnAction::Throw,			"throw" },
				{ EnAction::Crouch,			"crouch" },
				{ EnAction::Interact,		"interact" },
				{ EnAction::Reload,			"reload" },
				{ EnAction::Slide,			"slide" },
				{ EnAction::JustDodge,		"justGuard" },	//! フェーズ1で保存した割り当てを引き継ぐ。
			};
			constexpr int ACTION_NAME_COUNT = static_cast<int>(sizeof(ACTION_NAMES) / sizeof(ACTION_NAMES[0]));

			struct ButtonName
			{
				nsK2EngineLow::EnButton button;
				const char* name;
			};

			/* TSV の button 列とエンジンの仮想ボタン。*/
			const ButtonName BUTTON_NAMES[] =
			{
				{ nsK2EngineLow::enButtonA,"A" },
				{ nsK2EngineLow::enButtonB,"B" },
				{ nsK2EngineLow::enButtonX,"X" },
				{ nsK2EngineLow::enButtonY,"Y" },
				{ nsK2EngineLow::enButtonLB1,"LB" },
				{ nsK2EngineLow::enButtonRB1,"RB" },
				{ nsK2EngineLow::enButtonLB2,"LT" },
				{ nsK2EngineLow::enButtonRB2,"RT" },
				{ nsK2EngineLow::enButtonLB3,"L3" },
				{ nsK2EngineLow::enButtonRB3,"R3" },
				{ nsK2EngineLow::enButtonUp,"Up" },
				{ nsK2EngineLow::enButtonDown,"Down" },
				{ nsK2EngineLow::enButtonLeft,"Left" },
				{ nsK2EngineLow::enButtonRight,"Right" },
				{ nsK2EngineLow::enButtonStart,"Menu" },
				{ nsK2EngineLow::enButtonSelect,"View" },
			};

			/* BUTTON_NAMES の要素数。*/
			constexpr int BUTTON_NAME_COUNT = static_cast<int>(sizeof(BUTTON_NAMES) / sizeof(BUTTON_NAMES[0]));


			/**
			 * @brief 
			 * @param text 
			 * @param outAction 
			 * @return 
			 */
			bool ToAction(const std::string& text, EnAction& outAction)
			{
				/* 表から操作名を探す。*/
				for (int i = 0; i < ACTION_NAME_COUNT; i++)
				{
					if (text == ACTION_NAMES[i].name)
					{
						outAction = ACTION_NAMES[i].action;
						return true;
					}
				}
				return false;
			}


			/**
			 * @brief 
			 * @param text 
			 * @param outButton 
			 * @return 
			 */
			bool ToButton(const std::string& text, nsK2EngineLow::EnButton& outButton)
			{
				/* 表からボタンを探す。*/
				for (int i = 0; i < BUTTON_NAME_COUNT; i++)
				{
					if (text == BUTTON_NAMES[i].name)
					{
						outButton = BUTTON_NAMES[i].button;
						return true;
					}
				}
				return false;
			}


			/**
			 * @brief 
			 * @param button 
			 * @return 
			 */
			const char* FromButton(nsK2EngineLow::EnButton button)
			{
				/* 表からボタン名を探す。*/
				for (int i = 0; i < BUTTON_NAME_COUNT; i++)
				{
					if (BUTTON_NAMES[i].button == button)
						return BUTTON_NAMES[i].name;
				}
				return nullptr;
			}
		}


		bool PadConfigStore::Load(InputMapper& mapper)
		{
			/* TSVを読み込む。無いときは既定値のまま。*/
			nsK2EngineLow::nsSystem::nsTSVFile::TSVTable table;
			if (!table.Load(TSV_PATH))
				return false;

			/* TSVの行から操作名とボタンを読み、パッド割当だけ上書きする。*/
			for (int row = 0; row < table.GetRowCount(); row++)
			{
				EnAction action = EnAction::Count;
				nsK2EngineLow::EnButton button = nsK2EngineLow::enButtonA;

				/* 名前が変換できた行だけ上書きする。*/
				if (!ToAction(table.GetString(row, "action"), action))
					continue;
				if (!ToButton(table.GetString(row, "button"), button))
					continue;

				mapper.RemapPadButton(action, button);
			}
			return true;
		}


		bool PadConfigStore::Save()
		{
			/* TSVファイルを開く。*/
			std::ofstream file(TSV_PATH);

			/* ファイルを開く。*/
			if (!file.is_open())
				return false;

			file << "action\tbutton\n";

			InputMapper& mapper = InputMapper::GetInputManager();

			/* 操作名とパッド割当をTSVに書き込む。*/
			for (int i = 0; i < ACTION_NAME_COUNT; i++)
			{
				nsK2EngineLow::EnButton button = nsK2EngineLow::enButtonA;
				if (!mapper.TryGetPadButton(ACTION_NAMES[i].action, button))
					continue;

				const char* buttonName = FromButton(button);
				if (buttonName == nullptr)
					continue;

				file << ACTION_NAMES[i].name << "\t" << buttonName << "\n";
			}
			return true;
		}


		bool PadConfigStore::Reset(InputMapper& mapper)
		{
			/* 既定のパッド割当に戻す。*/
			mapper.ResetGameplayToDefault();

			/* TSV も既定で上書きする。*/
			return Save();
		}
	}
}
