
#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>

#include "../Models/ProjectConfig.h"

#include "ProjectManager.h"

import Elevate;

namespace fs = std::filesystem;

namespace EL
{
	static constexpr std::string_view templatePath = "/Templates/";
	static constexpr std::string_view templateDescriptionFile = "description.txt";
	static constexpr std::string_view templateIconFile = "icon.png";
	static constexpr std::string_view projectConfigFile = ".eeproj";

	/// <summary>
	/// Simple function to take a project name and make a filesystem safe name
	/// </summary>
	/// <param name="name">The original name</param>
	/// <returns>The new filesystem safe name</returns>
	std::string MakeDirectoryName(std::string_view name)
	{
		std::string result(name);

		for (char& c : result)
		{
			if (c == ' ')
			{
				c = '_';
			}
		}

		return result;
	}

	ProjectManager::ProjectManager()
	{
		RefreshProjectList();
	}

	bool ProjectManager::CreateNewProject(const ProjectCreationProps& props)
	{
		// Create the project object and add it to the listd
		Project project;
		project.Name = props.Name;
		project.Path = props.Path;
		project.Id = (uint32_t)m_projectList.Projects.size();
		project.UsesWwise = props.bUsesWwise;
		project.LastOpened = std::format("{:%Y-%m-%dT%H:%M:%SZ}", std::chrono::system_clock::now());

		const std::string directoryName = MakeDirectoryName(project.Name);
		const fs::path projectDir = fs::path(project.Path) / directoryName;

		// Check if the given path is valid
		if (!fs::exists(props.Path) || !fs::is_directory(props.Path))
		{
			Elevate::Logger::Error("The provided path is not a valid directory. : {}", projectDir.string().c_str());
			m_lastMessage = "The provided path is not a valid directory.";
			return false;
		}

		if (fs::exists(projectDir))
		{
			Elevate::Logger::Error("A directory with this path already exists. : {}", projectDir.string().c_str());
			m_lastMessage = "A directory with this path already exists.";
			return false;
		}

		// Check if the project already exists
		if (IsProjectValid(project))
		{
			Elevate::Logger::Error("A project is already present in the folder.");
			m_lastMessage = "A project is already present in the folder.";
			return false;
		}

		// Create the project based on the template
		try
		{
			fs::create_directory(projectDir);
			fs::copy(props.TemplatePath + "/Assets/", projectDir, fs::copy_options::recursive | fs::copy_options::overwrite_existing);

			// Save the project config as a .eeproj
			Elevate::JsonSerializer serializer;
			std::string serializedProject;

			serializer.Serialize(project.GenConfig().GetProperties(), serializedProject);

			const fs::path projectConfigPath = projectDir / projectConfigFile;
			std::ofstream outFile(projectConfigPath);

			if (outFile.is_open())
			{
				outFile << serializedProject;
				outFile.close();
			}
			else
			{
				Elevate::Logger::Error("Failed to write project config file at: {}", projectConfigPath.string());
				m_lastMessage = "Failed to create project configuration file.";
				return false;
			}
		}
		catch (fs::filesystem_error& e)
		{
			Elevate::Logger::Error("Error Filesystem: {0}", e.what());
			Elevate::Logger::Error("Error code: {0}", e.code().value());
			m_lastMessage = std::string("FileSystem Error : ") + e.what();
			return false;
		}

		project.IsValid = IsProjectValid(project);
		if (!project.IsValid)
		{
			Elevate::Logger::Error("Failed to create a valid project.");
			return false;
		}

		m_projectList.Projects.push_back(project);
		UpdateLocalProjectList();
		return true;
	}

	bool ProjectManager::AddProjectFromDisk(const std::string& projectDirectory)
	{
		const fs::path projectPath(projectDirectory);

		// Check if the given path is valid
		if (!fs::exists(projectPath) || !fs::is_directory(projectPath))
		{
			Elevate::Logger::Error("The provided path is not a valid directory. : {}", projectDirectory);
			m_lastMessage = "The provided path is not a valid directory.";
			return false;
		}

		// Check if already registered
		if (IsProjectAlreadyRegistered(projectPath))
		{
			Elevate::Logger::Warn("Project is already in the project list: {}", projectPath.string());
			m_lastMessage = "This project is already in your project list.";
			return false;
		}

		// Check the .eeproj file
		fs::path projectConfigPath = projectPath / std::string(projectConfigFile);
		if (!fs::exists(projectConfigPath))
		{
			Elevate::Logger::Error("The provided path is not a valid project directory : {}", projectDirectory);
			m_lastMessage = "The provided path is not a valid project.";
			return false;
		}

		Project project;
		Elevate::JsonSerializer serializer;
		std::string configContent = Elevate::Files::GetFileContent(projectConfigPath);

		if (!project.Deserialize(serializer, configContent))
		{
			Elevate::Logger::Error("Could not parse the project config file correctly.");
			m_lastMessage = "The provided path is not a valid project.";
			return false;
		}

		project.Path = projectPath.parent_path().string();

		Elevate::Logger::Info("Selected directory: {}", projectPath.string());
		Elevate::Logger::Info("Deserialized project name: '{}'", project.Name);
		Elevate::Logger::Info("Project parent path: '{}'", project.Path);
		Elevate::Logger::Info("Expected project directory: '{}'", (fs::path(project.Path) / project.Name).string());
		Elevate::Logger::Info("Expected config file: '{}'", (fs::path(project.Path) / project.Name / projectConfigFile).string());

		if (!IsProjectValid(project))
		{
			Elevate::Logger::Error("The project is not valid.");
			m_lastMessage = "The provided project is not valid.";
			return false;
		}

		m_projectList.Projects.push_back(project);
		UpdateLocalProjectList();
		return true;
	}

	void ProjectManager::UpdateProjectLastOpened(std::uint32_t projectId)
	{
		auto it = m_projectList.Projects.end();
		for (auto candidate = m_projectList.Projects.begin(); candidate != m_projectList.Projects.end(); ++candidate)
		{
			if (candidate->Id == projectId)
			{
				it = candidate;
				break;
			}
		}

		if (it != m_projectList.Projects.end())
		{
			it->LastOpened = std::format("{:%Y-%m-%dT%H:%M:%SZ}", std::chrono::system_clock::now());
			UpdateLocalProjectList();
		}
	}

	std::vector<ProjectTemplate> ProjectManager::GetProjectTemplates()
	{
		if (m_templatesLoaded)
		{
			return m_projectTemplates;
		}

		std::string fullTemplateDir = EE_RESOURCE_DIR + std::string(templatePath);

		if (!fs::exists(fullTemplateDir) || !fs::is_directory(fullTemplateDir))
		{
			Elevate::Logger::Warn("Templates directory does not exist: {}", fullTemplateDir);
			m_templatesLoaded = true;
			return m_projectTemplates;
		}

		for (const auto& entry : fs::directory_iterator(fullTemplateDir))
		{
			if (!entry.is_directory())
			{
				continue;
			}

			ProjectTemplate projTemplate;
			projTemplate.Path = entry.path().string();
			projTemplate.Name = entry.path().filename().string();

			std::string descriptionFile = projTemplate.Path + "/" + std::string(templateDescriptionFile);
			std::string thumbnailFile = projTemplate.Path + "/" + std::string(templateIconFile);

			if (fs::exists(descriptionFile))
			{
				projTemplate.Desription = Elevate::Files::GetFileContent(descriptionFile);
			}
			if (fs::exists(thumbnailFile))
			{
				projTemplate.Thumbnail = Elevate::Texture::CreateFromFile(thumbnailFile);
			}
			m_projectTemplates.push_back(projTemplate);
		}

		m_templatesLoaded = true;
		return m_projectTemplates;
	}

	void ProjectManager::RefreshProjectList()
	{
		Elevate::Logger::Info("Fetching local projects...");

		m_projectList.Projects.clear();

		std::string filePath = (Elevate::Paths::Content() / "projects.json").string();
		if (!fs::exists(filePath))
		{
			return;
		}

		std::string fileContent = Elevate::Files::GetFileContent(filePath);
		if (fileContent.empty())
		{
			return;
		}

		Elevate::Logger::Trace("Found the following projects : {}", fileContent);

		Elevate::JsonSerializer serializer;
		Elevate::ByteBuffer bytes = Elevate::ByteUtils::FromString(fileContent);

		Elevate::PropertySet props;
		if (serializer.Deserialize(bytes, props))
		{
			m_projectList.SetFromProperties(props);
			uint32_t nextId = 0;
			Elevate::Logger::Trace("Found {} projects.", m_projectList.Projects.size());
			for (auto& project : m_projectList.Projects)
			{
				project.Id = nextId++;
				project.IsValid = IsProjectValid(project);
			}
		}
		else
		{
			Elevate::Logger::Error("Could not deserialize the projects json content.");
		}
	}

	void ProjectManager::UpdateLocalProjectList()
	{
		Elevate::JsonSerializer serializer;
		Elevate::ByteBuffer bytes;

		serializer.Serialize(m_projectList.GetProperties(), bytes);

		Elevate::Logger::Info("Saving all of the following projects : ");
		std::string fileContent = Elevate::ByteUtils::ToString(bytes);
		Elevate::Logger::Trace("{}", fileContent);

		std::string filePath = (Elevate::Paths::Content() / "projects.json").string();
		std::ofstream outFile(filePath);

		if (outFile.is_open())
		{
			outFile << fileContent;
			outFile.close();
		}
		else
		{
			Elevate::Logger::Error("Failed to write projects config list file at: {}", filePath);
		}
	}

	bool ProjectManager::IsProjectValid(const Project& project) const
	{
		const fs::path projectDirectory = fs::path(project.Path) / MakeDirectoryName(project.Name);

		if (!fs::is_directory(projectDirectory))
		{
			return false;
		}

		return fs::is_regular_file(projectDirectory / projectConfigFile);
	}

	const std::vector<Project>& ProjectManager::GetProjectList()
	{
		for (auto& project : m_projectList.Projects)
		{
			project.IsValid = IsProjectValid(project);
		}

		return m_projectList.Projects;
	}

	void ProjectManager::RemoveProjectFromList(uint32_t projectId)
	{
		auto it = m_projectList.Projects.end();
		for (auto candidate = m_projectList.Projects.begin(); candidate != m_projectList.Projects.end(); ++candidate)
		{
			if (candidate->Id == projectId)
			{
				it = candidate;
				break;
			}
		}

		if (it != m_projectList.Projects.end())
		{
			Elevate::Logger::Info("Removing project '{}' (ID: {})", it->Name, projectId);

			m_projectList.Projects.erase(it);

			uint32_t nextId = 0;
			for (auto& project : m_projectList.Projects)
			{
				project.Id = nextId++;
			}

			UpdateLocalProjectList();
		}
		else
		{
			Elevate::Logger::Warn("RemoveProjectFromList: Project with ID {} was not found! File on disk was NOT updated.", projectId);
		}
	}

	bool ProjectManager::IsProjectAlreadyRegistered(const std::filesystem::path& projectPath) const
	{
		std::error_code ec;
		const fs::path normalizedPath = fs::weakly_canonical(projectPath, ec);

		if (ec)
		{
			return false;
		}

		for (const auto& project : m_projectList.Projects)
		{
			const fs::path registeredPath = fs::path(project.Path) / project.Name;
			const fs::path normalizedRegisteredPath = fs::weakly_canonical(registeredPath, ec);

			if (!ec && normalizedPath == normalizedRegisteredPath)
			{
				return true;
			}

			ec.clear();
		}

		return false;
	}

	std::string ProjectManager::GetLastMessage()
	{
		std::string temp = std::move(m_lastMessage);
		m_lastMessage = "";
		return temp;
	}
}