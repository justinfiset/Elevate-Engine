#include "ProjectController.h"

#include "../Managers/ProjectManager.h"
#include "../Services/Process/ProcessLauncher.h"

import Elevate;

namespace EL
{
	bool ProjectController::IsLoading()
	{
		return m_isCreating;
	}

	void ProjectController::UpdateLoading()
	{
		if (m_isCreating && m_creationFuture.valid())
		{
			if (m_creationFuture.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
			{
				bool success = m_creationFuture.get();
				m_isCreating = false;
				if (!success)
				{
					PushLastManagerError();
				}
				else
				{
					SetActiveTab(LauncherTab::ProjectList);
					PushNotification("Successfully created project.", Notification::MsgType::Success);
				}
			}
		}
	}

	void ProjectController::SetActiveTab(LauncherTab tab)
	{
		m_activeTab = tab;
		m_notifications.clear();
	}

	LauncherTab ProjectController::GetActiveTab() const
	{
		return m_activeTab;
	}

	std::vector<ProjectTemplate> ProjectController::GetProjectTemplates()
	{
		auto templates = m_manager.GetProjectTemplates();
		if (templates.empty())
		{
			PushNotification("No project template found.", Notification::MsgType::Warning);
		}
		return templates;
	}

	void ProjectController::OpenProject(std::uint32_t projectId)
	{
		Elevate::Logger::Info("Opening project with ID {}", projectId);

		const auto project = m_manager.GetProject(projectId);

		if (!project)
		{
			return;
		}

		// todo : remove this is a test only
		const std::filesystem::path editorPath = R"(C:\Git\Elevate-Engine\Build\bin\Editor_Debug-windows-x86_64\ElevateEditor\ElevateEditor.exe)";
		const std::filesystem::path projectPath = project->Path;

		const bool launched = ProcessLauncher::Launch(editorPath, {"--project", projectPath.string()}, editorPath.parent_path());

		if (!launched)
		{
			Elevate::Logger::Error("Failed to launch Elevate Editor.");
			return;
		}

		m_manager.UpdateProjectLastOpened(projectId);
	}

	bool ProjectController::CreateNewProject(const ProjectCreationProps& props)
	{
		m_notifications.clear();

		if (props.Name.empty())
		{
			PushNotification("You must enter a valid name for the project.", Notification::MsgType::Error);
			return false;
		}

		if (props.Path.empty())
		{
			PushNotification("You must enter a valid path for the project.", Notification::MsgType::Error);
			return false;
		}

		if (m_isCreating)
		{
			PushNotification("A project is already in creation. Please try again later.", Notification::MsgType::Error);
			return false;
		}

		m_isCreating = true;
		m_creationFuture = std::async(std::launch::async, [this, props]() { return m_manager.CreateNewProject(props); });

		return true;
	}

	const std::vector<Project>& ProjectController::GetProjectList()
	{
		return m_manager.GetProjectList();
	}

	void ProjectController::RemoveProjectFromList(uint32_t projectId)
	{
		m_manager.RemoveProjectFromList(projectId);
	}

	bool ProjectController::AddProjectFromDisk(const std::string& projectDirectory)
	{
		m_notifications.clear();

		if (!m_manager.AddProjectFromDisk(projectDirectory))
		{
			PushLastManagerError();
			return false;
		}

		PushNotification("Successfully added project.", Notification::MsgType::Success);
		return true;
	}

	void ProjectController::OpenDocumentation() const
	{
		Elevate::Shell::OpenURL(DocumentationURL);
	}

	void ProjectController::ReportIssue() const
	{
		Elevate::Shell::OpenURL(IssueReportURL);
	}

	void ProjectController::RateEngine() const
	{
		Elevate::Shell::OpenURL(RateEngineURL);
	}

	void ProjectController::PushNotification(const std::string& msg, Notification::MsgType type)
	{
		if (msg.empty())
			return;
		Notification notification;
		notification.Id = m_nextNotificationId++;
		notification.Message = msg;
		notification.Type = type;
		m_notifications.push_back(notification);
	}

	void ProjectController::RemoveNotification(uint16_t id)
	{
		auto it = m_notifications.end();
		for (auto candidate = m_notifications.begin(); candidate != m_notifications.end(); ++candidate)
		{
			if (candidate->Id == id)
			{
				it = candidate;
				break;
			}
		}

		if (it != m_notifications.end())
		{
			m_notifications.erase(it);
		}
	}

	const std::vector<Notification>& ProjectController::GetNotifications()
	{
		return m_notifications;
	}

	void ProjectController::PushLastManagerError()
	{
		PushNotification(m_manager.GetLastMessage(), Notification::MsgType::Error);
	}
}
