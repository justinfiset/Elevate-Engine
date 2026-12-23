#pragma once
#include <string>
#include <cstdint>
#include <memory>
#include <vector>

#include "ProjectConfig.h"
#include "Reflection.h"

import Elevate.Renderer.Texture;

namespace EL
{
	struct Project
	{
		BEGIN_STRUCT(Project);
		bool IsValid = false;
		uint32_t Id = 0;
		std::string Name = "";
		PROPERTY(Name);
		std::string Path = "";
		PROPERTY(Path);
		std::string LastOpened = "";
		PROPERTY(LastOpened);
		bool UsesWwise = false;
		PROPERTY(UsesWwise);
		END_STRUCT();

		ProjectConfig GenConfig()
		{
			ProjectConfig config;
			config.Name = Name;
			config.UsesWwise = UsesWwise;
			return config;
		}
	};

	struct ProjectList
	{
		BEGIN_STRUCT(ProjectList);
		std::vector<Project> Projects;
		PROPERTY(Projects);
		END_STRUCT();
	};

	struct ProjectTemplate
	{
		std::string Name = "";
		std::string Path = "";
		std::string Desription = "";
		std::shared_ptr<Elevate::Texture> Thumbnail = nullptr;
	};
}