module;

#include <memory>
#include <optional>

export module Elevate.Core.Application;

export import Elevate.Core.Application.GameContext;

// Foundations
import Elevate.Foundations.Services;
import Elevate.Foundations.Tasks;
// Core
import Elevate.Core.Window;
import Elevate.Core.Events;
import Elevate.Core.Layers.Layer;
import Elevate.Core.Layers.LayerStack;
import Elevate.Physics;
// UI
import Elevate.UI.Manager;

#ifdef EE_USES_WWISE
import Elevate.Audio.Wwise.SoundEngine;
#endif

export namespace Elevate
{
	class Application;
	using ApplicationFactory = Application* (*)();

	struct ApplicationArguments
	{
		int argc;
		char** argv;

		ApplicationArguments() = default;
		ApplicationArguments(int argc, char** argv) : argc(argc), argv(argv)
		{
		}
	};

	class Application
	{
	public:
		Application();
		virtual ~Application() = default;

		static void Start(int argc, char** argv, ApplicationFactory factory);
		void Init();

		void CreateLayers();
		virtual void OnCreateLayers()
		{
			// Overriden to add layers for the client's app
		}

		void CreateServiceProvider();
		void EngineFrame(bool skipEventPolling = false);
		void Run();
		void Exit();

		void OnEvent(Event& e);

		void PushLayer(Layer* layer);
		void PushOverlay(Layer* overlay);

		inline static Application& Get()
		{
			return *s_Instance;
		}
		inline Window& GetWindow()
		{
			return *m_Window;
		}
		static ApplicationArguments GetArguments();

		// GameContextState
		static const GameContextState& GetGameState();
		static void SetGameState(GameContextState newState);

		ServiceProvider& GetServices()
		{
			return *m_Provider;
		}

	protected:
		void OnStateChange(GameContextState oldState, GameContextState newState);

	private:
		/// Events Callback / Handler
		// Keyboard
		bool OnKeyPressedEvent(KeyPressedEvent& e);
		bool OnKeyReleasedEvent(KeyReleasedEvent& e);
		// Mouse
		bool OnMouseButtonPressedEvent(MouseButtonPressedEvent& e);
		bool OnMouseButtonReleasedEvent(MouseButtonReleasedEvent& e);
		// Window
		bool OnWindowClose(WindowCloseEvent& e);
		bool OnWindowFocusEvent(WindowFocusEvent& e);
		bool OnFramebufferResize(FramebufferResizeEvent& e);

		std::unique_ptr<Window> m_Window;

		std::optional<ServiceModuleRegistry> m_modules;
		std::unique_ptr<ServiceProvider> m_Provider;

		SharedService<ITaskScheduler> m_Scheduler;
		std::unique_ptr<PhysicsSystem> m_PhysicsSystem;
		LayerStack m_LayerStack;

		bool m_Running = true;
		bool m_hasFocus = true;

		SharedService<UI::Manager> m_UIManager;

		GameContextState m_state = Initializing;
		ApplicationArguments m_args;

		static Application* s_Instance;
	};
}