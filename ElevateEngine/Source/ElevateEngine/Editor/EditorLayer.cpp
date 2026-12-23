module;

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <format>
#include <string>
#include <optional>

#include "imgui.h"
#include <glm/glm.hpp>

module Elevate.Editor.Layer;

#ifdef EE_EDITOR_BUILD

// Core
import Elevate.Core.Application;
import Elevate.Core.Scene;
import Elevate.Core.Objects.Object;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Events.ApplicationEvent;
import Elevate.Core.Events.KeyEvent;
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Guid;
import Elevate.Foundations.Paths;
import Elevate.Foundations.Files.FileDialog;
// Renderer
import Elevate.Renderer.Texture;
import Elevate.Renderer.Meshes.Mesh;
import Elevate.Renderer.Models.Model;
import Elevate.Renderer.Camera;
import Elevate.Renderer.Framebuffers;
import Elevate.Renderer.Shaders;
import Elevate.Renderer.Commands;
import Elevate.Renderer.Renderer;
import Elevate.Renderer.Materials.Material;
// Input
import Elevate.Input;
// Editor
import Elevate.Editor.Selection;
import Elevate.Editor.Camera;
import Elevate.Editor.Commands.GameobjectCommand;
import Elevate.Editor.Renderer;
import Elevate.Editor.Renderer.ScenePreviewRenderer;
import Elevate.Editor.Renderer.Thumbnail.ProjectThumbnailCapture;
import Elevate.Editor.Widgets.ToolbarButton;
import Elevate.Editor.Systems.AssetOpenSystem;
import Elevate.Theme;
import Elevate.Editor.Resources;
// Panels
import Elevate.Editor.Panels.EditorPanel;
import Elevate.Editor.Panels.AnalyserPanel;
import Elevate.Editor.Panels.ScenePanel;
import Elevate.Editor.Panels.HierarchyPanel;
import Elevate.Editor.Panels.StatisticsPanel;
import Elevate.Editor.Panels.AssetBrowserPanel;
import Elevate.Editor.Panels.ConsolePanel;
import Elevate.Editor.Panels.ProfilerPanel;
import Elevate.Editor.Commands.GameObjectShapeCommands;

namespace Elevate::Editor
{
	EditorLayer* EditorLayer::s_Instance = nullptr;

	EditorLayer::EditorLayer()
	{
		s_Instance = this;

		AssetOpenSystem::RegisterHandler("eescene",
			[](const std::string& path)
			{
				EditorLayer::Get().RequestOpenScene(path);
				return true;
			});

		CameraManager::SetEditorCameraProvider([]() -> Camera* { return EditorLayer::Get().GetCamera(); });
		ScenePreviewRenderer::SetSceneManagerProvider(
			[]() -> std::shared_ptr<SceneManager> { return Application::Get().GetServices().Resolve<SceneManager>(); });
		const TextureMetadata iconMeta = TextureMetadataBuilder::UIIcon(48);
		m_playTexture = Texture::CreateFromFile(Resources::Icons::Light::Colored::Play, iconMeta);
		m_pauseTexture = Texture::CreateFromFile(Resources::Icons::Light::Pause, iconMeta);
		m_stopTexture = Texture::CreateFromFile(Resources::Icons::Light::Stop, iconMeta);
		m_coloredStopTexture = Texture::CreateFromFile(Resources::Icons::Light::Colored::Stop, iconMeta);

		ShaderManager::LoadShader("editor/billboard", "editor://Shaders/Billboard.vert", "editor://Shaders/Billboard.frag");

		InitUI();
	}

	void EditorLayer::InitUI()
	{
		CreatePanel<ConsolePanel>();
		CreatePanel<HierarchyPanel>();
		m_scenePanel = &CreatePanel<ScenePanel>();
		CreatePanel<AnalyserPanel>();
		m_assetBrowserPanel = &CreatePanel<AssetBrowserPanel>();
		CreatePanel<StatisticsPanel>();
		CreatePanel<ProfilerPanel>();

#ifdef EE_USES_WWISE
		CreatePanel<WwiseBrowserPanel>();
#endif // #ifdef EE_USES_WWISE
	}

	void EditorLayer::StartPlayMode()
	{
		if (std::shared_ptr<Scene> runtimeScene = m_sceneManager ? m_sceneManager->GetCurrentScene(SceneType::RuntimeScene) : nullptr)
		{
			m_runtimeSceneSnapshot = SceneSerializer::SerializeToMemory(*runtimeScene.get());

			if (!m_runtimeSceneSnapshot)
			{
				CoreLogger::Error("EditorLayer: failed to capture runtime scene snapshot.");
				return;
			}
		}

		ProjectThumbnailCapture::Capture();
		m_scenePanel->RequestFocus();
		Application::SetGameState(GameContextState::Runtime);
	}

	void EditorLayer::StopPlayMode()
	{
		Application::SetGameState(GameContextState::EditorMode);

		if (std::shared_ptr<Scene> runtimeScene = m_sceneManager ? m_sceneManager->GetCurrentScene(SceneType::RuntimeScene) : nullptr)
		{
			if (!SceneSerializer::LoadFromMemory(*m_runtimeSceneSnapshot, *runtimeScene))
			{
				CoreLogger::Error("EditorLayer: failed to restore runtime scene snapshot.");
			}
		}
	}

	namespace
	{
		std::string EnsureSceneExtension(std::string path)
		{
			const std::string extension = ".eescene";
			if (path.size() >= extension.size() && path.compare(path.size() - extension.size(), extension.size(), extension) == 0)
			{
				return path;
			}

			return path + extension;
		}

		void PushAccentButtonColors(const ImVec4& color)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, color);
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(color.x + 0.08f, color.y + 0.08f, color.z + 0.08f, color.w));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(color.x + 0.16f, color.y + 0.16f, color.z + 0.16f, color.w));
		}

		void PopAccentButtonColors()
		{
			ImGui::PopStyleColor(3);
		}

		float SplitModalButtonWidth(size_t buttonCount)
		{
			const float spacing = ImGui::GetStyle().ItemSpacing.x;
			const float available = ImGui::GetContentRegionAvail().x;
			const float width = (available - spacing * static_cast<float>(buttonCount - 1)) / static_cast<float>(buttonCount);
			return width > 1.0f ? width : 1.0f;
		}
	}

	void EditorLayer::RequestSaveSettings()
	{
		auto store = Application::Get().GetServices().Resolve<Settings::SettingStore>();
		auto* userSettings = store->GetUserSettings();

		if (m_assetBrowserPanel)
		{
			auto* browser = static_cast<AssetBrowserPanel*>(m_assetBrowserPanel);
			userSettings->ContentBrowser.LastOpenedFolder = browser->GetCurrentPath().string();
		}

		if (m_sceneManager && !m_currentScenePath.empty())
		{
			if (const std::shared_ptr<Scene> currentScene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene))
			{
				userSettings->Scene.LastOpenedScene = currentScene->GetGuid();
			}
		}

		store->SaveSettings();
	}

	void EditorLayer::RestoreUserSettings()
	{
		auto store = Application::Get().GetServices().Resolve<Settings::SettingStore>();
		const auto* userSettings = store->GetUserSettings();

		if (m_assetBrowserPanel)
		{
			auto* browser = static_cast<AssetBrowserPanel*>(m_assetBrowserPanel);
			browser->SetCurrentPath(userSettings->ContentBrowser.LastOpenedFolder);
		}

		const Guid lastSceneGuid = userSettings->Scene.LastOpenedScene;
		if (!lastSceneGuid.IsValid())
		{
			return;
		}

		const std::string scenePath = SceneSerializer::FindSceneFileByGuid(lastSceneGuid, Paths::Content().string());
		if (scenePath.empty())
		{
			CoreLogger::Warn("Editor: could not find the last opened scene '{}'.", lastSceneGuid.ToString());
			return;
		}

		if (LoadSceneFromFile(scenePath))
		{
			AssetBrowserPanel::RequestRefresh();
			CoreLogger::Info("Editor: reopened the last scene '{}'.", scenePath);
		}
	}

	void EditorLayer::RequestSaveScene(bool openAfterSave)
	{
		if (!openAfterSave)
		{
			m_sceneToOpenAfterSave.clear();
		}

		const std::shared_ptr<Scene> scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene);
		if (!scene)
		{
			CoreLogger::Error("Cannot save a scene: no runtime scene is active.");
			return;
		}

		m_pendingSceneSave = true;
		FileDialog::RequestSaveFile("Save scene", m_currentScenePath.empty() ? "content://" : m_currentScenePath, {"*.eescene"}, "Elevate Scene (*.eescene)");
	}

	void EditorLayer::RequestOpenScene()
	{
		m_pendingSceneSave = false;
		m_sceneToOpenAfterSave.clear();
		FileDialog::RequestOpenFile(
			"Open scene", m_currentScenePath.empty() ? "content://" : m_currentScenePath, {"*.eescene"}, "Elevate Scene (*.eescene)", false);
	}

	void EditorLayer::RequestOpenScene(const std::string& path)
	{
		if (path.empty())
		{
			return;
		}

		m_pendingSceneOpenPath = EnsureSceneExtension(path);
		m_openScenePrompt = true;
	}

	bool EditorLayer::SaveSceneToFile(const std::string& path)
	{
		const std::shared_ptr<Scene> scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene);
		if (!scene)
		{
			CoreLogger::Error("Cannot save a scene: no runtime scene is active.");
			return false;
		}

		EditorViewRecord view;
		view.Position = m_CameraObject->GetPosition();
		view.Rotation = m_CameraObject->GetRotationQuat();

		if (!SceneSerializer::SaveToFile(path, *scene, &view))
		{
			return false;
		}

		m_currentScenePath = path;
		AssetBrowserPanel::RequestRefresh();
		RequestSaveSettings();
		ProjectThumbnailCapture::Capture();
		return true;
	}

	bool EditorLayer::LoadSceneFromFile(const std::string& path)
	{
		Application::SetGameState(GameContextState::EditorMode);

		const std::shared_ptr<Scene> scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene);
		if (!scene)
		{
			CoreLogger::Error("Cannot load a scene: no runtime scene is active.");
			return false;
		}

		std::optional<EditorViewRecord> view;
		if (!SceneSerializer::LoadFromFile(path, *scene, &view))
		{
			return false;
		}

		if (view)
		{
			m_CameraObject->SetPosition(view->Position);
			m_CameraObject->SetRotationQuat(view->Rotation);
			GetCamera()->SyncFromTransform();
		}

		m_currentScenePath = path;
		RequestSaveSettings();
		ProjectThumbnailCapture::RequestCapture();
		return true;
	}

	void EditorLayer::NewScene()
	{
		if (Application::GetGameState() != GameContextState::EditorMode)
		{
			StopPlayMode();
		}

		ProjectThumbnailCapture::Capture();

		std::shared_ptr<Scene> scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene);
		if (!scene)
		{
			scene = m_sceneManager->CreateScene("Untitled", SceneType::RuntimeScene);
		}
		else
		{
			SceneSerializer::Clear(*scene);
		}

		scene->SetName("Untitled");
		scene->SetGuid(Guid::New());
		scene->SetSkyboxPath("");
		SceneSerializer::ApplyEnvironment(*scene, "");

		// Play needs a runtime camera, so give every new scene a sensible
		// default one instead of leaving the viewport empty.
		const std::shared_ptr<GameObject> camera = GameObject::Create("Camera", scene);
		camera->SetPosition({0.0f, 1.0f, 5.0f});
		camera->AddComponent<Camera>();

		Selection::SelectObject(nullptr);

		m_currentScenePath.clear();
		m_runtimeSceneSnapshot.reset();
		m_pendingSceneOpenPath.clear();
		m_sceneToOpenAfterSave.clear();

		AssetBrowserPanel::RequestRefresh();
		RequestSaveSettings();
	}

	void EditorLayer::PollSceneFileDialog()
	{
		std::string selectedPath;
		if (!FileDialog::DisplayAndGetResult(selectedPath) || selectedPath.empty())
			return;

		const bool isSave = m_pendingSceneSave;
		m_pendingSceneSave = false;

		const std::string path = EnsureSceneExtension(std::move(selectedPath));
		const bool success = isSave ? SaveSceneToFile(path) : LoadSceneFromFile(path);

		if (success && isSave && !m_sceneToOpenAfterSave.empty())
		{
			const std::string nextPath = m_sceneToOpenAfterSave;
			m_sceneToOpenAfterSave.clear();
			LoadSceneFromFile(nextPath);
		}
	}

	void EditorLayer::DrawSceneOpenConfirmation()
	{
		if (m_openScenePrompt)
		{
			ImGui::OpenPopup("Save before opening scene?");
			m_openScenePrompt = false;
		}

		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal("Save before opening scene?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			return;
		}

		const std::string sceneName = std::filesystem::path(m_pendingSceneOpenPath).filename().string();
		ImGui::Text("Save the current scene before opening '%s'?", sceneName.c_str());
		if (m_currentScenePath.empty())
		{
			ImGui::TextDisabled("The current scene has not been saved yet.");
		}
		else
		{
			ImGui::TextDisabled("Current: %s", m_currentScenePath.c_str());
		}
		ImGui::Separator();

		const float buttonWidth = SplitModalButtonWidth(3);

		PushAccentButtonColors(ImVec4(0.16f, 0.55f, 0.28f, 1.0f));
		const bool saveAndOpen = ImGui::Button("Save & Open", ImVec2(buttonWidth, 0)) || ImGui::IsKeyPressed(ImGuiKey_Enter);
		PopAccentButtonColors();

		if (saveAndOpen)
		{
			const std::string nextPath = m_pendingSceneOpenPath;
			m_pendingSceneOpenPath.clear();

			if (m_currentScenePath.empty())
			{
				m_sceneToOpenAfterSave = nextPath;
				RequestSaveScene(true);
			}
			else if (SaveSceneToFile(m_currentScenePath))
			{
				LoadSceneFromFile(nextPath);
			}

			ImGui::CloseCurrentPopup();
		}

		ImGui::SameLine();
		PushAccentButtonColors(ImVec4(0.72f, 0.38f, 0.10f, 1.0f));
		const bool openWithoutSaving = ImGui::Button("Open without saving", ImVec2(buttonWidth, 0));
		PopAccentButtonColors();

		if (openWithoutSaving)
		{
			const std::string nextPath = m_pendingSceneOpenPath;
			m_pendingSceneOpenPath.clear();
			LoadSceneFromFile(nextPath);
			ImGui::CloseCurrentPopup();
		}

		ImGui::SameLine();
		PushAccentButtonColors(ImVec4(0.22f, 0.24f, 0.27f, 1.0f));
		const bool cancel = ImGui::Button("Cancel", ImVec2(buttonWidth, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape);
		PopAccentButtonColors();

		if (cancel)
		{
			m_pendingSceneOpenPath.clear();
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}

	void EditorLayer::OnAttach()
	{
		SetDarkTheme();

		Application::Get().GetServices().Resolve<Settings::SettingStore>()->LoadSettings();
		m_sceneManager = Application::Get().GetServices().Resolve<SceneManager>();
		m_EditorScene = m_sceneManager->CreateScene("Editor", SceneType::EditorScene);

		// Create an initial runtime scene with a camera so Play is usable before
		// a scene has been opened. Loading a scene replaces this object.
		const std::shared_ptr<Scene> runtimeScene = m_sceneManager->CreateScene("Untitled", SceneType::RuntimeScene);
		const std::shared_ptr<GameObject> runtimeCamera = GameObject::Create("Camera", runtimeScene);
		runtimeCamera->SetPosition({0.0f, 1.0f, 5.0f});
		runtimeCamera->AddComponent<Camera>();

		// Editor Camera
		m_CameraObject = GameObject::Create("Editor Camera", m_EditorScene);
		m_CameraObject->AddComponent<EditorCamera>(60.0f);

		// Setup the grid shader ///////////////////////////
		m_GridShader = Shader::CreateFromFiles("editor://Shaders/grid.vert", "editor://Shaders/grid.frag");

		MaterialPtr gridMaterial = MaterialRegistry::LoadMaterial(m_GridShader);
		gridMaterial->Set<glm::vec4>("lineColor", {0.9, 0.9, 0.9, 0.5});
		gridMaterial->Set<glm::vec4>("backgroundColor", {0.6, 0.6, 0.6, 0.025});
		//////////////////////////////////////////////

		// Grid
		m_GridObject = GameObject::Create("Editor Grid", m_EditorScene);
		Model& gridModel = m_GridObject->AddComponent<Model>(PrimitiveType::Plane);

		RenderState gridState;
		gridState.BlendMode = BlendModeType::Alpha;
		gridState.CullMode = CullFace::None;
		gridState.DepthTest = true;
		gridState.DepthWrite = false;
		gridMaterial->SetRenderState(gridState);
		gridMaterial->SetBucket(RenderBucketType::Editor);
		gridModel.SetMaterial(gridMaterial);
		m_GridObject->SetScale({50, 50, 50});

		// Selection outline
		m_OutlineShader = ShaderManager::LoadShader("editor/outline", "editor://Shaders/Outline.vert", "editor://Shaders/Outline.frag");
		if (m_OutlineShader)
		{
			m_OutlineMaterial = MaterialRegistry::LoadMaterial(m_OutlineShader);
			if (m_OutlineMaterial)
			{
				// Orange rim: expanded shell, back faces only.
				m_OutlineMaterial->Set<glm::vec4>("outlineColor", {1.0f, 0.5f, 0.05f, 1.0f});
				// Roughly 2-3 px on screen, with a floor for close-up weapons.
				m_OutlineMaterial->Set<float>("outlineThickness", 0.0025f);
				m_OutlineMaterial->Set<float>("outlineMinThickness", 0.002f);

				RenderState outlineState;
				outlineState.BlendMode = BlendModeType::None;
				outlineState.CullMode = CullFace::Front;
				outlineState.DepthTest = true;
				outlineState.DepthWrite = false;
				outlineState.DepthFunc = DepthFunction::LessEqual;
				m_OutlineMaterial->SetRenderState(outlineState);
				m_OutlineMaterial->SetBucket(RenderBucketType::Editor);
			}
		}

		RestoreUserSettings();
	}

	void EditorLayer::Cleanup()
	{
		ProjectThumbnailCapture::CaptureNow();
		ProjectThumbnailCapture::Shutdown();
		RequestSaveSettings();
	}

	void EditorLayer::OnUpdate()
	{
		for (auto& widgetPtr : m_widgets)
			widgetPtr->OnUpdate();

		m_EditorScene->UpdateScene();

		// UpdateScene gates runtime scenes on the game context, so this only
		// ticks while Play is active.
		if (auto runtimeScene = m_sceneManager ? m_sceneManager->GetCurrentScene(SceneType::RuntimeScene) : nullptr)
		{
			runtimeScene->UpdateScene();
		}

		ExecuteStack(); // Execute the command buffer
	}

	namespace
	{
		void RenderSelectionOutline(const std::shared_ptr<GameObject>& object, const MaterialPtr& outlineMaterial)
		{
			if (!object || !outlineMaterial)
			{
				return;
			}

			// Selecting a parent (Player) also outlines its children.
			if (const auto* model = object->GetComponent<Model>())
			{
				model->RenderOutline(outlineMaterial);
			}

			for (const auto& child : object->GetChilds())
			{
				RenderSelectionOutline(child.ToShared(), outlineMaterial);
			}
		}
	}

	void EditorLayer::OnRender()
	{
		if (!Renderer::HasMainFrameBegun())
		{
			if (auto runtimeScene = m_sceneManager ? m_sceneManager->GetCurrentScene(SceneType::RuntimeScene) : nullptr)
			{
				if (Camera* cam = CameraManager::GetCurrent())
				{
					Renderer::BeginFrame(runtimeScene, *cam);
					runtimeScene->RenderScene();
				}
			}
		}

		EditorRenderer::BeginFrame();

		// Rendering the editor grid
		glm::vec3 camPos = m_CameraObject->GetPosition();
		// todo use materials instead
		Renderer::BindShader(m_GridShader);
		m_GridShader->SetProjectionViewMatrix(GetCamera()->GenViewProjectionMatrix());
		m_GridObject->SetPosition({camPos.x, 0, camPos.z});

		m_EditorScene->RenderScene();

		// Editor-only helpers; hide them during Play.
		const bool isEditorMode = Application::GetGameState() == GameContextState::EditorMode;

		std::shared_ptr<EEObject> lockedObj = Selection::GetSelectedObject().lock();
		if (isEditorMode && lockedObj)
		{
			if (auto gameObject = std::dynamic_pointer_cast<GameObject>(lockedObj))
			{
				gameObject->RenderWhenSelected();
				RenderSelectionOutline(gameObject, m_OutlineMaterial);
			}
		}
	}

	void EditorLayer::OnImGuiRender()
	{
		ImGuiIO& io = ImGui::GetIO();

		// Capture/poll before ScenePanel rescales the main framebuffer for the next frame.
		ProjectThumbnailCapture::Update();

		PollSceneFileDialog();
		DrawSceneOpenConfirmation();

		// MENU
		if (ImGui::BeginMainMenuBar())
		{
			if (ImGui::BeginMenu("File"))
			{
				if (ImGui::MenuItem("New scene"))
				{
					NewScene();
				}
				if (ImGui::MenuItem("Save scene"))
				{
					RequestSaveScene();
				}
				if (ImGui::MenuItem("Open scene"))
				{
					RequestOpenScene();
				}
				if (ImGui::MenuItem("Exit"))
				{
					ProjectThumbnailCapture::CaptureNow();
					ProjectThumbnailCapture::Shutdown();
					RequestSaveSettings();
					exit(0);
				}
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("Edit"))
			{
				if (ImGui::MenuItem("Undo"))
				{
					Undo();
				}
				if (ImGui::MenuItem("Redo"))
				{
					Redo();
				}
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("Create"))
			{
				if (ImGui::MenuItem("Empty GameObject"))
				{
					if (auto scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene))
					{
						Execute(std::make_unique<AddGameobjectCommand>(scene));
					}
				}

				if (ImGui::BeginMenu("Shapes"))
				{
					if (ImGui::MenuItem("Cube"))
					{
						if (auto scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene))
						{
							Execute(std::make_unique<AddGameObjectShapeCommand>(scene, PrimitiveType::Cube));
						}
					}

					if (ImGui::MenuItem("Plane"))
					{
						if (auto scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene))
						{
							Execute(std::make_unique<AddGameObjectShapeCommand>(scene, PrimitiveType::Plane));
						}
					}

					if (ImGui::MenuItem("Quad"))
					{
						if (auto scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene))
						{
							Execute(std::make_unique<AddGameObjectShapeCommand>(scene, PrimitiveType::Quad));
						}
					}

					if (ImGui::MenuItem("UV Sphere"))
					{
						if (auto scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene))
						{
							Execute(std::make_unique<AddGameObjectShapeCommand>(scene, PrimitiveType::UVSphere));
						}
					}

					if (ImGui::MenuItem("Capsule"))
					{
						if (auto scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene))
						{
							Execute(std::make_unique<AddGameObjectShapeCommand>(scene, PrimitiveType::Capsule));
						}
					}

					ImGui::EndMenu();
				}

				// TODO ADD OTHER MODELS
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("Preferences"))
			{
				if (ImGui::BeginMenu("Theme"))
				{
					if (ImGui::MenuItem("Dark", NULL, GetCurrentTheme() == Theme::Dark))
					{
						SetDarkTheme();
					}
					if (ImGui::MenuItem("Light", NULL, GetCurrentTheme() == Theme::Light))
					{
						SetLightTheme();
					}
					ImGui::EndMenu();
				}
				ImGui::EndMenu();
			}

			ImGui::EndMainMenuBar();
		}

		ImGuiViewport* viewport = ImGui::GetMainViewport();

		float toolbarHeight = 50.0f;

		ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x, viewport->Pos.y + toolbarHeight + ImGui::GetFrameHeight()));
		ImGui::SetNextWindowSize(ImVec2(viewport->Size.x, viewport->Size.y - ImGui::GetFrameHeight() - toolbarHeight));
		ImGui::SetNextWindowViewport(viewport->ID);

		ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
										ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoBackground;

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0)); // Prevent a weird black stripe arround the dockspace
		ImGui::Begin("DockSpaceWindow", nullptr, window_flags);

		ImGuiID dockspace_id = ImGui::GetID("MyDockspace");
		ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);

		ImGui::End();
		ImGui::PopStyleVar();

		ImGui::SetNextWindowPos(viewport->Pos + ImVec2(0, ImGui::GetFrameHeight()));
		ImGui::SetNextWindowSize(ImVec2(viewport->Size.x, toolbarHeight));
		ImGuiWindowFlags toolbarFlags =
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoDocking;

		ImGui::Begin("Toolbar", nullptr, toolbarFlags);

		constexpr float toolbarButtonSize = 32.0f;
		constexpr float toolbarIconSize = 24.0f;

		const float controlsWidth = toolbarButtonSize * 2.0f + ImGui::GetStyle().ItemSpacing.x;
		ImGui::SetCursorPos(ImVec2((viewport->Size.x - controlsWidth) * 0.5f, ImGui::GetCursorPosY()));

		bool isPlaying = Application::GetGameState() == GameContextState::Runtime;
		bool canPlay = CameraManager::GetRuntime() != nullptr;
		bool isInEditorMode = Application::GetGameState() == GameContextState::EditorMode;

		Widgets::ToolbarButtonOptions playOptions;
		playOptions.Icon = isPlaying ? m_pauseTexture : m_playTexture;
		playOptions.Tooltip = isPlaying ? "Pause" : "Play";
		playOptions.IconSize = toolbarIconSize;
		playOptions.Size = ImVec2(toolbarButtonSize, toolbarButtonSize);
		playOptions.ID = "PlayPause";
		playOptions.Enabled = isPlaying || canPlay;

		Widgets::ToolbarButton(playOptions,
			[this, isPlaying]()
			{
				if (isPlaying)
				{
					Application::SetGameState(GameContextState::Paused);
				}
				else
				{
					StartPlayMode();
				}
			});

		ImGui::SameLine();

		Widgets::ToolbarButtonOptions stopOptions;
		stopOptions.Icon = isInEditorMode ? m_stopTexture : m_coloredStopTexture;
		stopOptions.Tooltip = "Stop";
		stopOptions.IconSize = toolbarIconSize;
		stopOptions.Size = ImVec2(toolbarButtonSize, toolbarButtonSize);
		stopOptions.ID = "Stop";
		stopOptions.Enabled = !isInEditorMode;

		Widgets::ToolbarButton(stopOptions, [this]() { StopPlayMode(); });

		ImGui::End();

		for (auto& widgetPtr : m_widgets)
			widgetPtr->OnImGuiRender();
	}

	void EditorLayer::OnEvent(Event& event)
	{
		switch (event.GetEventType())
		{
		case EventType::KeyPressed:
		{
			KeyEvent& ke = (KeyEvent&)event;

			if (ke.GetKeyCode() == KeyCode::Delete)
			{
				if (auto lockedObj = Selection::GetSelectedObject().lock())
				{
					if (auto gameObj = std::dynamic_pointer_cast<GameObject>(lockedObj))
					{
						Execute(std::make_unique<DeleteGameobjectCommand>(gameObj));
					}
				}
			}

			const bool controlHeld = Input::IsKeyPressed(KeyCode::LeftControl) || Input::IsKeyPressed(KeyCode::RightControl);

			if (controlHeld)
			{
				if (ke.GetKeyCode() == KeyCode::Z)
				{
					Undo();
				}
				else if (ke.GetKeyCode() == KeyCode::Y)
				{
					Redo();
				}
				else if (ke.GetKeyCode() == KeyCode::S)
				{
					if (Application::GetGameState() == GameContextState::EditorMode)
					{
						if (m_currentScenePath.empty())
						{
							RequestSaveScene();
						}
						else
						{
							SaveSceneToFile(m_currentScenePath);
						}
					}

					event.Handled = true;
				}
			}
			break;
		}
		case EventType::GameContextChanged:
		{
			auto& contextEvent = static_cast<GameContextEvent&>(event);
			auto state = contextEvent.GetNewState();
			if (state == GameContextState::Runtime)
			{
				if (std::shared_ptr<Scene> runtimeScene = m_sceneManager ? m_sceneManager->GetCurrentScene(SceneType::RuntimeScene) : nullptr)
				{
					runtimeScene->OnAwake();
					runtimeScene->OnStart();
				}
			}
			else if (state == GameContextState::EditorMode)
			{
			}
			break;
		}
		case EventType::WindowClose:
		{
			ProjectThumbnailCapture::CaptureNow();
			RequestSaveSettings();
			break;
		}
		default:
			break;
		}

		if (m_EditorScene)
		{
			m_EditorScene->Notify(event);
		}

		// Runtime components (input, camera look, ...) must receive events
		// while playing, just like they do in the standalone game. Context
		// changes are always forwarded so components can release input when
		// Play stops or pauses.
		if (auto runtimeScene = m_sceneManager ? m_sceneManager->GetCurrentScene(SceneType::RuntimeScene) : nullptr)
		{
			const bool isContextChange = event.GetEventType() == EventType::GameContextChanged;
			if (isContextChange || Application::GetGameState() != GameContextState::EditorMode)
			{
				runtimeScene->Notify(event);
			}
		}
	}

	EditorCamera* EditorLayer::GetCamera()
	{
		return m_CameraObject->GetComponent<EditorCamera>();
	}
}

#endif // EE_EDITOR_BUILD
