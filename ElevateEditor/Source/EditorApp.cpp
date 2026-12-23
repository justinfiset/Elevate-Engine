#include <CLI/CLI.hpp>

#include "Models/CommandLineOptions.h"

import Elevate;

class EditorLayer : public Elevate::Layer
{
public:
	EditorLayer() : Layer("Application")
	{
	}

	void OnAttach() override
	{
	}

	void OnImGuiRender() override
	{
	}
};

class EditorApp : public Elevate::Application
{
public:
	EditorApp()
	{
		PushLayer(new EditorLayer());
	}
	~EditorApp() = default;
};

namespace Elevate
{
	Application* CreateApplication();

	Elevate::Application* Elevate::CreateApplication()
	{
		return new EditorApp();
	}

	namespace Editor
	{
		void OpenProject(std::filesystem::path projectPath)
		{
			Paths::SetProjectRoot(projectPath);
			// Todo : go in the user settings, load the assets and open the recent scene
		}

		void HandleProjectArg(const CommandLineOptions& options)
		{
			if (options.projectPath.has_value())
			{
				OpenProject(options.projectPath.value());
			}
		}
	}
}

int main(int argc, char** argv)
{
	Elevate::Editor::CommandLineOptions options;

	CLI::App cliApp("Elevate Editor");
	cliApp.set_version_flag("--version", "Elevate Editor 0.0.1");
	cliApp.add_option("-p,--project", options.projectPath, "Path to the project to open")->check(CLI::ExistingDirectory);
	CLI11_PARSE(cliApp, argc, argv);

	Elevate::Editor::HandleProjectArg(options);

	Elevate::Application::Start(argc, argv, &Elevate::CreateApplication);
}