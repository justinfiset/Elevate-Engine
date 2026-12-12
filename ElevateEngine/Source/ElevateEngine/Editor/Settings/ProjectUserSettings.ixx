module;

#include <string>

#include "Reflection.h"

export module Elevate.Editor.Settings:UserSettings;

import Elevate.Foundations.Guid;

export namespace Elevate::Editor::Settings
{
	struct ContentBrowserUserSettings
	{
		BEGIN_STRUCT(ContentBrowserUserSettings);

		std::string LastOpenedFolder;
		PROPERTY(LastOpenedFolder);

		END_STRUCT();
	};

	struct SceneUserSettings
	{
		BEGIN_STRUCT(SceneUserSettings);

		Guid LastOpenedScene;
		PROPERTY(LastOpenedScene);

		END_STRUCT();
	};

	struct ProjectUserSettings
	{
		BEGIN_STRUCT(ProjectUserSettings);

		ProjectUserSettings() = default;

		ContentBrowserUserSettings ContentBrowser;
		PROPERTY(ContentBrowser);

		SceneUserSettings Scene;
		PROPERTY(Scene);

		END_STRUCT();
	};
}
