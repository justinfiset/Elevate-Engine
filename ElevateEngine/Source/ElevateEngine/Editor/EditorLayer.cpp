module;

#include <cstdlib>
#include <memory>
#include <format>

#include "imgui.h"
#include <glm/glm.hpp>

module Elevate.Editor.Layer;

#ifdef EE_EDITOR_BUILD

// Core
import Elevate.Core.Application;
import Elevate.Core.Scene;
import Elevate.Core.Objects.Object;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Events.KeyEvent;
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
import Elevate.Editor.Camera;
import Elevate.Editor.Commands.GameobjectCommand;
import Elevate.Editor.Renderer.ScenePreviewRenderer;
import Elevate.Theme;
import Elevate.Editor.Resources;
// Panels
import Elevate.Editor.Panels.AnalyserPanel;
import Elevate.Editor.Panels.ScenePanel;
import Elevate.Editor.Panels.HierarchyPanel;
import Elevate.Editor.Panels.StatisticsPanel;
import Elevate.Editor.Panels.AssetBrowserPanel;
import Elevate.Editor.Panels.ConsolePanel;
import Elevate.Editor.Panels.ProfilerPanel;

namespace Elevate::Editor
{
	EditorLayer* EditorLayer::s_Instance = nullptr;

	EditorLayer::EditorLayer()
	{
		s_Instance = this;
		CameraManager::SetEditorCameraProvider([]() -> Camera* { return EditorLayer::Get().GetCamera(); });
		ScenePreviewRenderer::SetSceneManagerProvider([]() -> std::shared_ptr<SceneManager> {
			return Application::Get().GetServices().Resolve<SceneManager>();
		});
		m_playTexture = Texture::CreateFromFile(Resources::Icons::Light::Colored::Play);
		m_pauseTexture = Texture::CreateFromFile(Resources::Icons::Light::Pause);
		m_stopTexture = Texture::CreateFromFile(Resources::Icons::Light::Stop);
		m_coloredStopTexture = Texture::CreateFromFile(Resources::Icons::Light::Colored::Stop);

		ShaderManager::LoadShader(
			"editor/billboard",
			"editor://Shaders/Billboard.vert",
			"editor://Shaders/Billboard.frag"
		);

		InitUI();
	}

	void EditorLayer::InitUI()
	{
		CreateWidget<ConsolePanel>();
		CreateWidget<HierarchyPanel>();
		CreateWidget<ScenePanel>();
		CreateWidget<AnalyserPanel>();
		CreateWidget<AssetBrowserPanel>();
		CreateWidget<StatisticsPanel>();
		CreateWidget<ProfilerPanel>();

#ifdef EE_USES_WWISE
		CreateWidget<WwiseBrowserPanel>();
#endif // #ifdef EE_USES_WWISE
	}

	void EditorLayer::OnAttach()
	{
		SetDarkTheme();

		m_sceneManager = Application::Get().GetServices().Resolve<SceneManager>();
		m_EditorScene = m_sceneManager->CreateScene("Editor", SceneType::EditorScene);

		// Editor Camera
		m_CameraObject = GameObject::Create("Editor Camera", m_EditorScene);
		m_CameraObject->AddComponent<EditorCamera>(60.0f);

		// Setup the grid shader ///////////////////////////
		m_GridShader = Shader::CreateFromFiles(
			"editor://Shaders/grid.vert",
			"editor://Shaders/grid.frag"
		);

		MaterialPtr gridMaterial = MaterialRegistry::LoadMaterial(m_GridShader);
		gridMaterial->Set<glm::vec4>("lineColor", { 0.9, 0.9, 0.9, 0.5 });
		gridMaterial->Set<glm::vec4>("backgroundColor", { 0.6, 0.6, 0.6, 0.025 });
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
		m_GridObject->SetScale({ 50, 50, 50 });
	}

	void EditorLayer::OnUpdate()
	{
		for (auto& widgetPtr : m_widgets)
			widgetPtr->OnUpdate();

		m_EditorScene->UpdateScene();

		ExecuteStack(); // Execute the command buffer
	}

	void EditorLayer::OnRender()
	{
		// Rendering the editor grid
		glm::vec3 camPos = m_CameraObject->GetPosition();
		// todo use materials instead
		Renderer::BindShader(m_GridShader);
		m_GridShader->SetProjectionViewMatrix(GetCamera()->GenViewProjectionMatrix());
		m_GridObject->SetPosition({ camPos.x, 0, camPos.z });

		m_EditorScene->RenderScene();

		std::shared_ptr<EEObject> lockedObj = m_SelectedObject.lock();
		if (lockedObj)
		{
			if (auto gameObject = std::dynamic_pointer_cast<GameObject>(lockedObj))
			{
				gameObject->RenderWhenSelected();
			}
		}
	}

	void EditorLayer::OnImGuiRender()
	{
		ImGuiIO& io = ImGui::GetIO();

		// MENU
		if (ImGui::BeginMainMenuBar())
		{
			if (ImGui::BeginMenu("File"))
			{
				// TODO IMPL. FEATURES
				// TODO handle projects
				if (ImGui::MenuItem("New project")) { /* Action pour cr�er une nouvelle sc�ne */ }
				if (ImGui::MenuItem("Open project")) { /* Action pour ouvrir un fichier */ }
				if (ImGui::MenuItem("Save")) { /* Action pour sauvegarder */ }
				if (ImGui::MenuItem("Exit")) { exit(0); }
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("Edit"))
			{
				// TODO impl. action stack
				if (ImGui::MenuItem("Undo")) { /* Action pour annuler */ }
				if (ImGui::MenuItem("Redo")) { /* Action pour refaire */ }
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("Objects"))
			{
				// TODO: CONVERT TO COMMANDS
				if (ImGui::MenuItem("Cube")) {
					std::shared_ptr<Scene> scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene);
					if (scene)
					{
						std::shared_ptr<Elevate::GameObject> obj = Elevate::GameObject::Create("Cube", scene);
						obj->AddComponent<Elevate::Model>(PrimitiveType::Cube);
					}
				}
				if (ImGui::MenuItem("Plane")) {
					std::shared_ptr<Scene> scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene);
					if (scene)
					{
						std::shared_ptr<Elevate::GameObject> obj = Elevate::GameObject::Create("Plane", scene);
						obj->AddComponent<Elevate::Model>(PrimitiveType::Plane);
					}
				}
				if (ImGui::MenuItem("Quad")) {
					std::shared_ptr<Scene> scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene);
					if (scene)
					{
						std::shared_ptr<Elevate::GameObject> obj = Elevate::GameObject::Create("Quad", scene);
						obj->AddComponent<Elevate::Model>(PrimitiveType::Quad);
					}
				}
				if (ImGui::MenuItem("UV Sphere")) {
					std::shared_ptr<Scene> scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene);
					if (scene)
					{
						std::shared_ptr<Elevate::GameObject> obj = Elevate::GameObject::Create("UV Sphere", scene);
						obj->AddComponent<Elevate::Model>(PrimitiveType::UVSphere);
					}
				}
				if (ImGui::MenuItem("Capsule")) {
					std::shared_ptr<Scene> scene = m_sceneManager->GetCurrentScene(SceneType::RuntimeScene);
					if (scene)
					{
						std::shared_ptr<Elevate::GameObject> obj = Elevate::GameObject::Create("Capsule", scene);
						obj->AddComponent<Elevate::Model>(PrimitiveType::Capsule);
					}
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

		ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
			ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
			ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoBackground;

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0)); // Prevent a weird black stripe arround the dockspace
		ImGui::Begin("DockSpaceWindow", nullptr, window_flags);

		ImGuiID dockspace_id = ImGui::GetID("MyDockspace");
		ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);

		ImGui::End();
		ImGui::PopStyleVar();

		ImGui::SetNextWindowPos(viewport->Pos + ImVec2(0, ImGui::GetFrameHeight()));
		ImGui::SetNextWindowSize(ImVec2(viewport->Size.x, toolbarHeight));
		ImGuiWindowFlags toolbarFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoDocking;

		ImGui::Begin("Toolbar", nullptr, toolbarFlags);

		ImGui::SetCursorPosX(viewport->Size.x / 2 - toolbarHeight);
		bool isPlaying = Application::GetGameState() == GameContextState::Runtime;
		bool canPlay = CameraManager::GetRuntime() != nullptr;
		ImTextureID playTexID = isPlaying ? (ImTextureID)m_pauseTexture->GetNativeHandle() : (ImTextureID)m_playTexture->GetNativeHandle();
		ImGui::BeginDisabled(!isPlaying && !canPlay);
		if (ImGui::ImageButton(isPlaying ? "Pause" : "Play", playTexID, ImVec2(32, 32)))
		{
			if (isPlaying)
			{
				Application::SetGameState(GameContextState::Paused);
			}
			else
			{
				Application::SetGameState(GameContextState::Runtime);
			}
		}
		ImGui::EndDisabled();

		ImGui::SameLine();
		bool isInEditorMode = Application::GetGameState() == GameContextState::EditorMode;
		ImTextureID stopTexID = isInEditorMode ? (ImTextureID)m_stopTexture->GetNativeHandle() : (ImTextureID)m_coloredStopTexture->GetNativeHandle();
		ImGui::BeginDisabled(isInEditorMode);
		if (ImGui::ImageButton("Stop", stopTexID, ImVec2(32, 32)))
		{
			Application::SetGameState(GameContextState::EditorMode);
		}
		ImGui::EndDisabled();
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
				if (auto lockedObj = m_SelectedObject.lock())
				{
					if (auto gameObj = std::dynamic_pointer_cast<GameObject>(lockedObj))
					{
						Execute(std::make_unique<DeleteGameobjectCommand>(gameObj));
					}
				}
			}

			if (Input::IsKeyPressed(KeyCode::LeftControl))
			{
				if (ke.GetKeyCode() == KeyCode::Z)
				{
					Undo();
				}
				else if (ke.GetKeyCode() == KeyCode::Y)
				{
					Redo();
				}
			}
			break;
		}
		default:
			break;
		}

		if (m_EditorScene)
		{
			m_EditorScene->Notify(event);
		}
	}

	EditorCamera* EditorLayer::GetCamera()
	{
		return m_CameraObject->GetComponent<EditorCamera>();
	}

	void EditorLayer::SelectObject(const EEObjectPtr<EEObject>& newSelection)
	{
		if (newSelection) {
			m_SelectedObject = newSelection.ToWeak();
		}
		else {
			m_SelectedObject.reset();
		}
	}
}

#endif // EE_EDITOR_BUILD