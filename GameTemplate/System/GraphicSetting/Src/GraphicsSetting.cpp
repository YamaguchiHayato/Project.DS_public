#include "pch.h"
#include "GraphicsSetting.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace
{
	const char* SETTING_PATH = "Assets/data/graphicSetting.tsv"; //! 設定ファイルの場所。
	constexpr int SETTING_VERSION = 1; // ヴァルプルギスの解禁状態を保存する設定形式のバージョン。
	const nsApp::nsData::SettingRange DIFFICULTY_RANGE = { "difficulty", 0.0f, 3.0f, 1.0f, 1.0f }; //! 難易度の保存名、範囲、刻み幅、初期値。
}

namespace nsApp
{
	namespace nsData
	{
		void GraphicsSetting::FillDefault()
		{
			camera_.FillDefault();
			control_.FillDefault();
			video_.FillDefault();
			sound_.FillDefault();
		}


		bool GraphicsSetting::Load()
		{
			/* 先にデフォルトの値を設定する。ファイルに無い項目はこのまま残る。*/
			FillDefault();
			difficulty_ = Difficulty::Normal;
			valpurgisUnlocked_ = false;

			/* 設定項目を反映するTSVファイルを読み込む。*/
			std::ifstream file(SETTING_PATH);

			/* ファイルが開けなかった場合、デフォルトの値のまま終わる。*/
			if (!file.is_open())
				return false;

			/* 1行目は項目名なので読み飛ばす。*/
			std::string line;
			std::getline(file, line);

			int version = 0; // 読み込んだ設定形式のバージョン。
			bool unlocked = false; // 設定から読み取った解禁状態。
			while (std::getline(file, line))
			{
				/* タブ区切りで分割する。*/
				const std::size_t tab = line.find('\t');
				if (tab == std::string::npos)
					continue;

				/* 項目名と値を取得する。stof は数字でない値で例外を投げるので、落ちない strtof を使う。*/
				const std::string name = line.substr(0, tab);
				const char* const begin = line.c_str() + tab + 1; // 設定値の数値変換を始める位置。
				char* end = nullptr; // 数字として読み取れた範囲の終点。
				const float value = std::strtof(begin, &end); // 読み込んだ設定値。
				if (begin == end || !std::isfinite(value))
					continue;

				/* 項目名を持っているカテゴリが受け取る。*/
				if (name == "version" && std::isfinite(value))
					version = value == SETTING_VERSION ? SETTING_VERSION : 0;
				if (name == "valpurgisUnlocked")
					unlocked = value == 1.0f;
				if (name == DIFFICULTY_RANGE.key_)
					SetValue(SettingCategory::Gameplay, 0, value);
				if (camera_.Read(name, value)) continue;
				if (control_.Read(name, value)) continue;
				if (video_.Read(name, value)) continue;
				sound_.Read(name, value);
			}

			valpurgisUnlocked_ = version == SETTING_VERSION && unlocked;
			return true;
		}


		bool GraphicsSetting::Save()
		{
			/* 設定項目を反映するTSVファイルを保存する。*/
			const std::filesystem::path temporary = std::string(SETTING_PATH) + ".tmp"; // 設定を置き換える前に保存内容を書き込む一時ファイル。
			std::ofstream file(temporary); // 一時ファイルへの出力ストリーム。
			if (!file.is_open())
				return false;

			/* ヘッダー行のあと、カテゴリごとに書き込む。*/
			file << "name\tvalue\n";
			camera_.Write(file);
			control_.Write(file);
			video_.Write(file);
			sound_.Write(file);
			file << "version\t" << SETTING_VERSION << '\n';
			file << DIFFICULTY_RANGE.key_ << '\t' << static_cast<int>(difficulty_) << '\n';
			file << "valpurgisUnlocked\t" << valpurgisUnlocked_ << '\n';
			file.close();
			std::error_code error; // 保存ファイルの入れ替えに失敗したときの理由。
			if (!file.fail())
			{
				std::filesystem::rename(temporary, SETTING_PATH, error);
				if (!error)
					return true;
			}
			std::filesystem::remove(temporary, error);
			return false;
		}


		bool GraphicsSetting::UnlockValpurgis()
		{
			valpurgisUnlocked_ = true;
			return Save();
		}


		void GraphicsSetting::SetFOV(float fov)
		{
			camera_.Set(CameraItem::Fov, fov);
		}


		void GraphicsSetting::SetSensitivity(float sensitivity)
		{
			control_.Set(ControlItem::Sensitivity, sensitivity);
		}


		void GraphicsSetting::SetBrightness(float brightness)
		{
			video_.Set(VideoItem::Brightness, brightness);
		}


		void GraphicsSetting::SetWindowSize(unsigned int width, unsigned int height)
		{
			video_.SetWindowSize(width, height);
		}


		float GraphicsSetting::GetValue(SettingCategory category, int index)const
		{
			/* カテゴリごとに項目の列挙が違うので、番号を各カテゴリの列挙に変えて読む。*/
			switch (category)
			{
			case SettingCategory::Camera:
				return camera_.Get(static_cast<CameraItem>(index));
			case SettingCategory::Control:
				return control_.Get(static_cast<ControlItem>(index));
			case SettingCategory::Video:
				return video_.Get(static_cast<VideoItem>(index));
			case SettingCategory::Sound:
				return sound_.Get(static_cast<SoundItem>(index));
			case SettingCategory::Gameplay:
				return static_cast<float>(difficulty_);
			default:
				return 0.0f;
			}
		}


		void GraphicsSetting::SetValue(SettingCategory category, int index, float value)
		{
			/* カテゴリごとに項目の列挙が違うので、番号を各カテゴリの列挙に変えて入れる。*/
			switch (category)
			{
			case SettingCategory::Camera:
				camera_.Set(static_cast<CameraItem>(index), value);
				break;
			case SettingCategory::Control:
				control_.Set(static_cast<ControlItem>(index), value);
				break;
			case SettingCategory::Video:
				video_.Set(static_cast<VideoItem>(index), value);
				break;
			case SettingCategory::Sound:
				sound_.Set(static_cast<SoundItem>(index), value);
				break;
			case SettingCategory::Gameplay:
				if (std::isfinite(value))
					difficulty_ = static_cast<Difficulty>(std::lround(std::clamp(value, DIFFICULTY_RANGE.min, DIFFICULTY_RANGE.max)));
				break;
			default:
				break;
			}
		}


		const SettingRange& GraphicsSetting::GetRange(SettingCategory category, int index)const
		{
			/* カテゴリごとに項目の列挙が違うので、番号を各カテゴリの列挙に変えて引く。*/
			switch (category)
			{
			case SettingCategory::Control:
				return control_.GetRange(static_cast<ControlItem>(index));
			case SettingCategory::Video:
				return video_.GetRange(static_cast<VideoItem>(index));
			case SettingCategory::Sound:
				return sound_.GetRange(static_cast<SoundItem>(index));
			case SettingCategory::Gameplay:
				return DIFFICULTY_RANGE;
			case SettingCategory::Camera:
			default:
				return camera_.GetRange(static_cast<CameraItem>(index));
			}
		}
	}
}