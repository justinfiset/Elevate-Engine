module;

#include <filesystem>
#include <format>
#include <functional>

#ifdef EE_PLATFORM_WEB
#include <emscripten.h>
#endif

#include <ElevateEngine/Renderer/RendererBackend.h>

module Elevate.Core.Application;

import Elevate.Foundations.Time;
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Assert;
import Elevate.Foundations.Paths;
import Elevate.Core.Assets.AssetRegistry;
import Elevate.Core.Layers.Layer;
import Elevate.Core.Layers.ImGuiLayer;
import Elevate.Core.Layers.LayerStack;
import Elevate.Core.Window;
import Elevate.Core.Events;
import Elevate.Audio.SoundEngine;
#ifdef EE_USES_WWISE
import Elevate.Audio.Wwise.SoundEngine;
#endif
import Elevate.Renderer.Texture;
import Elevate.Renderer.Renderer;
import Elevate.Input;
import Elevate.Physics.PhysicsSystem;

import Elevate.Foundations.DI;
import Elevate.Core.DI;
import Elevate.Renderer.DI;
import Elevate.UI.DI;

#ifdef EE_EDITOR_BUILD
import Elevate.Editor.Layer;
import Elevate.Editor.DI;
#endif

namespace Elevate
{
#define BIND_EVENT_FN(x) std::bind(&Application::x, this, std::placeholders::_1)

	Application* Application::s_Instance = nullptr;

	Application::Application()
	{
		Assert::That(!s_Instance, "Application already exists!");
		s_Instance = this;
		SetGameStateProvider([]() { return Application::GetGameState(); });

		CoreLogger::Trace("Current working directory : {}", std::filesystem::current_path().string().c_str());
		CoreLogger::Trace("Resource dir: {}", std::string(EE_RESOURCE_DIR));
		CoreLogger::Trace("Engine dir: {}", Paths::Engine().string());
#ifdef EE_EDITOR_BUILD
		CoreLogger::Trace("Editor dir: {}", Paths::Editor().string());
#endif
		CoreLogger::Trace("Content dir: {}", Paths::Content().string());

		m_Window = std::unique_ptr<Window>(Window::Create());
		m_Window->SetEventCallback(BIND_EVENT_FN(OnEvent));

		// Dependency Injection
		CreateServiceProvider();

		// We need to update it each frame
		m_Scheduler = m_Provider->Resolve<ITaskScheduler>();
		TextureManager::SetScheduler(m_Scheduler);

		m_PhysicsSystem = PhysicsSystem::Create();
		m_PhysicsSystem->Init();
	}

	void Application::CreateServiceProvider()
	{
		ServiceCollection collection;

		m_modules = ServiceModuleRegistry::Create()
						.Register<FoundationsServiceModule>()
						.Register<CoreServiceModule>()
						.Register<RendererServiceModule>()
						.Register<UIServiceModule>()
#ifdef EE_EDITOR_BUILD
						.Register<EditorServiceModule>()
#endif
						.Build(collection);

		m_Provider = std::make_unique<ServiceProvider>(std::move(collection).Build());
	}

	void Application::PushLayer(Layer* layer)
	{
		m_LayerStack.PushLayer(layer);
		layer->OnAttach();
	}

	void Application::PushOverlay(Layer* overlay)
	{
		m_LayerStack.PushOverlay(overlay);
		overlay->OnAttach();
	}

	// Event Dispatcher
	void Application::OnEvent(Event& e)
	{
		EventDispatcher dispatcher(e);
		dispatcher.Dispatch<WindowCloseEvent>(BIND_EVENT_FN(OnWindowClose));
		dispatcher.Dispatch<WindowFocusEvent>(BIND_EVENT_FN(OnWindowFocusEvent));
		dispatcher.Dispatch<FramebufferResizeEvent>(BIND_EVENT_FN(OnFramebufferResize));

		// Keyboard
		dispatcher.Dispatch<KeyPressedEvent>(BIND_EVENT_FN(OnKeyPressedEvent));
		dispatcher.Dispatch<KeyReleasedEvent>(BIND_EVENT_FN(OnKeyReleasedEvent));

		// Mousse
		dispatcher.Dispatch<MouseButtonPressedEvent>(BIND_EVENT_FN(OnMouseButtonPressedEvent));
		dispatcher.Dispatch<MouseButtonReleasedEvent>(BIND_EVENT_FN(OnMouseButtonReleasedEvent));

		if (m_UIManager && m_UIManager->OnEvent(e))
		{
			e.Handled = true;
			return;
		}

		for (auto it = m_LayerStack.end(); it != m_LayerStack.begin();)
		{
			(*--it)->OnEvent(e);
			if (e.Handled)
				break;
		}
	}

#ifdef EE_PLATFORM_WEB
	// Intermediate function to call the main loop in web builds
	void WebMainLoop(void* arg)
	{
		static_cast<Application*>(arg)->EngineFrame();
	}
#endif

	void Application::Start(int argc, char** argv, ApplicationFactory factory)
	{
		CoreLogger::Info("Initializing ElevateEngine...");

		if (!factory)
		{
			CoreLogger::Error("No application factory provided.");
			return;
		}

		auto app = factory();

		app->m_args = ApplicationArguments(argc, argv);
		app->Init();
		CoreLogger::Trace("Application Initialized.");
		app->Run();

#ifndef EE_PLATFORM_WEB
		delete app;
#endif
	}

	void Application::Init()
	{
		AssetRegistry::Init(); // todo : move to the core config
		RendererBackend::Register();
		m_modules->Configure(*m_Provider);

		// Todo : move to a sound engine factory that can be configured in the project config. This is a temporary solution to support Wwise.
#ifdef EE_USES_WWISE
		if (!SoundEngine::GetImpl())
		{
			CoreLogger::Info("Creating Wwise SoundEngine implementation...");
			SoundEngine::SetImplementation(Audio::Wwise::CreateWwiseSoundEngine(*m_Scheduler.get()));
		}
#endif

		Renderer::Init(m_Window->GetFramebufferWidth(), m_Window->GetFramebufferHeight());

#ifndef EE_PLATFORM_WEB
		SoundEngine::Init(); // todo move to audio module DI config
#endif

		m_UIManager = m_Provider->Resolve<UI::Manager>();
		m_UIManager->Init(*m_Window);

		CreateLayers();
	}

	void Application::CreateLayers()
	{

		PushOverlay(new ImGuiLayer());

		OnCreateLayers();

#ifdef EE_EDITOR_BUILD
		PushOverlay(new Editor::EditorLayer());
		SetGameState(GameContextState::EditorMode);
#else
		SetGameState(GameContextState::Runtime);
#endif
	}

	void Application::EngineFrame(bool skipEventPolling) // Each frame
	{
		static float lastTime = 0.0f;

#if !EE_ASSERTS_ENABLED
		try
		{
#endif // #if EE_ASSERTS_ENABLED \
			// TIME UPDATE //////////////////
			float currentTime = Time::GetCurrentTime();
			float rawDeltaTime = currentTime - lastTime;
			float deltaTime = std::min(rawDeltaTime, 0.25f); // Clamping to prevent weird behaviours
			Time::Update((float)m_Window->GetTime(), deltaTime);
			lastTime = currentTime;
			/////////////////////////////////

			m_Scheduler->Update();
			m_UIManager->Update(deltaTime);
			SoundEngine::Update();

			SoundEngine::RenderAudio();
			m_PhysicsSystem->Update(Time::GetDeltaTime());
			TextureManager::UpdateLoadingTextures();

			for (Layer* layer : m_LayerStack)
			{
				layer->OnUpdate();
			}

			// Draw Layers and Scenes
			for (Layer* layer : m_LayerStack)
			{
				layer->OnRender();
			}

			Renderer::RenderFrame();

			// If not in the editor, dump the content of the main color buffer to the main buffer
#ifndef EE_EDITOR_BUILD
			Renderer::Present(m_Window->GetFramebufferWidth(), m_Window->GetFramebufferHeight());
#endif

			// imgui
			for (Layer* layer : m_LayerStack)
			{
				layer->OnImGuiRenderBegin();
			}

			for (Layer* layer : m_LayerStack)
			{
				layer->OnImGuiRender();
			}

			for (Layer* layer : m_LayerStack)
			{
				layer->OnImGuiRenderEnd();
			}

			// Composite the UI on top of the rendered scene and ImGui so it is
			// never cleared by later render passes.
			Renderer::InvalidateStateCache();
			m_UIManager->Render();
			Renderer::InvalidateStateCache(); // Clear the renderer state after UI rendering
			Input::ManageMidStates();		  // Manage Key/Button up and down state

			Renderer::FlushBuffers();
			// Poll events and swap buffers
			m_Window->OnUpdate(skipEventPolling);

#ifdef EE_PLATFORM_WEB
			if (!m_Running)
			{
				emscripten_cancel_main_loop();
				Exit();
			}
#endif

#if !EE_ASSERTS_ENABLED
		}
		catch (const std::exception& exc)
		{
			CoreLogger::Error("{}", exc.what());
		}
#endif // #if EE_ASSERTS_ENABLED
	}

	void Application::Run()
	{
#ifdef EE_PLATFORM_WEB
		emscripten_set_main_loop_arg(WebMainLoop, this, 0, true);
#else
		while (m_Running)
		{
			EngineFrame();
		}
		Exit();
#endif
	}

	void Application::Exit()
	{
		for (Layer* layer : m_LayerStack)
		{
			layer->Cleanup();
		}

		SoundEngine::Terminate();
		m_PhysicsSystem->Shutdown();
		m_UIManager->Shutdown();
		TextureManager::Shutdown();
		Renderer::Shutdown();
	}

	const GameContextState& Application::GetGameState()
	{
		return s_Instance->m_state;
	}

	void Application::SetGameState(GameContextState newState)
	{
		if (s_Instance->m_state != newState)
		{
			GameContextState oldState = s_Instance->m_state;
			s_Instance->m_state = newState;

			CoreLogger::Info("GameContext state changed from {} to {}", GetGameContextStateName(oldState), GetGameContextStateName(newState));

			s_Instance->OnStateChange(oldState, newState);
		}
	}

	ApplicationArguments Application::GetArguments()
	{
		return s_Instance->m_args;
	}

#pragma region Events
	void Application::OnStateChange(GameContextState oldState, GameContextState newState)
	{
		GameContextEvent e(oldState, newState);

		// Stop gameplay audio when leaving runtime so editor silence is clean.
		if (oldState == GameContextState::Runtime && newState != GameContextState::Runtime)
		{
			SoundEngine::StopAll(200);
		}

		if (PhysicsSystem::IsInitialized())
		{
			PhysicsSystem::Get().FlushAllBodies(); // Reset the physic system
		}

		OnEvent(e);
	}

	bool Application::OnKeyPressedEvent(KeyPressedEvent& e)
	{
		SoundEngine::EnsureInitialized();
		Input::OnKeyPressedEvent(e);
		return true;
	}

	bool Application::OnKeyReleasedEvent(KeyReleasedEvent& e)
	{
		Input::OnKeyReleasedEvent(e);
		return true;
	}

	bool Application::OnMouseButtonPressedEvent(MouseButtonPressedEvent& e)
	{
		SoundEngine::EnsureInitialized();
		Input::OnMouseButtonPressedEvent(e);
		return true;
	}

	bool Application::OnMouseButtonReleasedEvent(MouseButtonReleasedEvent& e)
	{
		Input::OnMouseButtonReleasedEvent(e);
		return true;
	}

	bool Application::OnWindowClose(WindowCloseEvent& e)
	{
		m_Running = false;
		return true;
	}

	bool Application::OnFramebufferResize(FramebufferResizeEvent& e)
	{
		Renderer::SetViewport(0, 0, e.GetWidth(), e.GetHeight());
		if (m_UIManager)
		{
			m_UIManager->OnResize(e.GetWidth(), e.GetHeight());
		}
		EngineFrame(true);
		return true;
	}

	bool Application::OnWindowFocusEvent(WindowFocusEvent& e)
	{
		Input::ResetAllStates();

		const bool hasFocus = e.GetFocusState();

		if (m_hasFocus == hasFocus)
		{
			return false;
		}

		m_hasFocus = hasFocus;

		if (!hasFocus)
		{
			Input::ResetAllStates();
			SoundEngine::Suspend(false);
		}
		else
		{
			SoundEngine::Wakeup();
		}

		return false;
	}

#pragma endregion
}