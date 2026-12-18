module;

#include <typeinfo>
#include <optional>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

export module Elevate.Editor.Layer;

#ifdef EE_EDITOR_BUILD

// Foundations
import Elevate.Foundations.Assert;
// Core
import Elevate.Core.Events.Event;
import Elevate.Core.Layers.Layer;
import Elevate.Core.Objects.Object;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Scene;
// Renderer
import Elevate.Renderer.Texture;
import Elevate.Renderer.Shaders;
import Elevate.Renderer.Materials.Material;
// Editor
import Elevate.Editor.Commands.Command;
import Elevate.Editor.Panels.EditorPanel;
import Elevate.Editor.Camera;
import Elevate.Editor.Settings;

#ifdef EE_USES_WWISE
import Elevate.Editor.Panels.Audio.WwiseBrowser;
#endif // #ifdef EE_USES_WWISE

export namespace Elevate::Editor
{
	class EditorLayer : public Layer, public CommandManager
	{
	public:
		EditorLayer();

		void InitUI();

		void StartPlayMode();
		void StopPlayMode();

		virtual void OnAttach() override;
		virtual void Cleanup() override;
		// virtual void OnDetach() {}
		virtual void OnUpdate() override;
		virtual void OnRender() override;
		virtual void OnImGuiRender() override;
		virtual void OnEvent(Event& event) override;

		EditorCamera* GetCamera();
		inline std::weak_ptr<Scene> GetScene()
		{
			return m_EditorScene;
		}

		inline static EditorLayer& Get()
		{
			return *s_Instance;
		}

		template <typename T>
			requires std::derived_from<T, EditorPanel>
		static T& CreatePanel()
		{
			auto panel = std::make_unique<T>();
			T& ref = *panel;
			Get().m_widgets.push_back(std::move(panel));
			return ref;
		}

	private:
		void RequestSaveSettings();
		void RestoreUserSettings();

		void RequestSaveScene(bool openAfterSave = false);
		void RequestOpenScene();
		void RequestOpenScene(const std::string& path);
		void PollSceneFileDialog();
		void NewScene();

		bool SaveSceneToFile(const std::string& path);
		bool LoadSceneFromFile(const std::string& path);
		void DrawSceneOpenConfirmation();

	private:
		std::shared_ptr<SceneManager> m_sceneManager;

		std::vector<std::unique_ptr<EditorPanel>> m_widgets;
		EditorPanel* m_scenePanel;
		EditorPanel* m_assetBrowserPanel;

		std::shared_ptr<Texture> m_playTexture;
		std::shared_ptr<Texture> m_pauseTexture;
		std::shared_ptr<Texture> m_stopTexture;
		std::shared_ptr<Texture> m_coloredStopTexture;

		std::shared_ptr<GameObject> m_CameraObject;

		// Editor Scene
		std::shared_ptr<Scene> m_EditorScene;

		// Grid
		std::shared_ptr<Shader> m_GridShader;
		std::shared_ptr<GameObject> m_GridObject;

		// Selection outline (orange rim around selected objects).
		std::shared_ptr<Shader> m_OutlineShader;
		MaterialPtr m_OutlineMaterial;

		bool m_themeIsSet = false;

		std::string m_currentScenePath;
		bool m_pendingSceneSave = false;

		std::string m_pendingSceneOpenPath;
		std::string m_sceneToOpenAfterSave;
		bool m_openScenePrompt = false;
		std::optional<std::string> m_runtimeSceneSnapshot;

		static EditorLayer* s_Instance;
	};
}

#endif // EE_EDITOR_BUILD