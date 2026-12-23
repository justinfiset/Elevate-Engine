#pragma once

#include <string>
#include <vector>
#include <filesystem>

#include "../Models/Project.h"

namespace EL
{
	struct ProjectCreationProps
	{
		std::string Name = "NewProject";
		std::string TemplatePath = "";
		std::string Path = "";
		bool bUsesWwise = false;
	};

	class ProjectManager
	{
		std::string m_configPath = "launcher_config.json";
		std::string m_lastMessage = "";
		ProjectList m_projectList;

		std::vector<ProjectTemplate> m_projectTemplates;
		bool m_templatesLoaded = false;

	public:
		ProjectManager();

		// Project Templates
		std::vector<ProjectTemplate> GetProjectTemplates();

		// Project Managment
		Project* GetProject(uint32_t projectId);
		bool CreateNewProject(const ProjectCreationProps& props);
		bool AddProjectFromDisk(const std::string& projectDirectory);
		void UpdateProjectLastOpened(std::uint32_t projectId);

		// Project List
		void RefreshProjectList();
		const std::vector<Project>& GetProjectList();
		void RemoveProjectFromList(uint32_t projectId);
		bool IsProjectAlreadyRegistered(const std::filesystem::path& projectPath) const;
		void UpdateLocalProjectList();
		bool IsProjectValid(const Project& project) const;

		std::string GetLastMessage();
	};
}