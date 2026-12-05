module;

#include <string>
#include <fstream>
#include <filesystem>

export module Elevate.Editor.Settings:Store;

import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Paths;
import Elevate.Foundations.Files;
import Elevate.Foundations.Bytes;
import Elevate.Serialization.PropertyField;
import Elevate.Serialization.JsonSerializer;

import :UserSettings;

namespace Elevate::Editor::Settings
{
	constexpr std::string_view k_userSettingsFolder = "UserSettings";
	constexpr std::string_view k_editorSettingFile = "Editor.json";
}

export namespace Elevate::Editor::Settings
{
	class SettingStore
	{
	public:
		SettingStore() = default;

		void LoadSettings()
		{
			LoadUserSettings();
		}

		void SaveSettings()
		{
			SaveUserSettings();
		}

		ProjectUserSettings* GetUserSettings()
		{
			return &m_UserSettings;
		}

	private:
		void LoadUserSettings()
		{
			std::filesystem::path path = Paths::Content().root_directory() / std::string(k_userSettingsFolder) / std::string(k_editorSettingFile);

			if (!std::filesystem::exists(path))
			{
				CoreLogger::Info("User settings file does not exist. Using defaults.");
				return;
			}

			std::string content = Files::GetFileContent(path.string());

			if (content.empty())
			{
				return;
			}

			PropertySet properties;
			JsonSerializer serializer;

			if (serializer.Deserialize(content, properties))
			{
				m_UserSettings.SetFromProperties(properties);
				m_UserSettingsLoaded = true;
			}
		}

		void SaveUserSettings()
		{
			std::filesystem::path path = Paths::Content().root_directory() / std::string(k_userSettingsFolder) / std::string(k_editorSettingFile);

			std::filesystem::create_directories(path.parent_path());

			std::string content;

			JsonSerializer serializer;
			serializer.Serialize(m_UserSettings.GetProperties(), content);

			std::ofstream outFile(path);

			if (outFile.is_open())
			{
				outFile << content;
				outFile.close();
			}
			else
			{
				CoreLogger::Warn("Failed to create user settings on disk at {}", path.string());
			}
		}

	private:
		ProjectUserSettings m_UserSettings;
		bool m_UserSettingsLoaded = false;
	};
}
