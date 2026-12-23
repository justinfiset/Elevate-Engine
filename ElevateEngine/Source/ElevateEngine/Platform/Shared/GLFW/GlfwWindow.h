#pragma once

#ifndef ELEVATE_WINDOW_IMPLEMENTATION
#include <string>

// Core
import Elevate.Core.Window;
import Elevate.Core.Events.Event;
// Renderer
import Elevate.Renderer.GraphicsContext;
#endif

#ifndef ELEVATE_GLFW_FORWARD_DECLARED
struct GLFWwindow;
#endif

namespace Elevate
{
	class GlfwWindow : public Window
	{
	public:
		GlfwWindow() = default;
		GlfwWindow(const WindowProps&);
		virtual ~GlfwWindow();

		void OnUpdate(bool skipEventPolling) override;

		inline unsigned int GetWidth() const override
		{
			return m_Data.Width;
		}
		inline unsigned int GetHeight() const override
		{
			return m_Data.Height;
		}
		inline bool GetFocus() const override
		{
			return m_Data.Focused;
		}

		// Widnow attributess
		inline void SetEventCallback(const EventCallbackFn& callback) override
		{
			m_Data.EventCallback = callback;
		}
		void SetVSync(bool enabled) override;
		bool IsVSync() const override;

		inline virtual void* GetNativeWindow() const override
		{
			return m_Window;
		};

		virtual void Init(const WindowProps& props) override;

		virtual double GetTime() const override;

	private:
		virtual void Shutdown();

		GLFWwindow* m_Window = nullptr;
		GraphicsContext* m_Context = nullptr;
	};
}
