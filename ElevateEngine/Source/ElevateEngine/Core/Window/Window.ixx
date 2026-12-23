module;

#include <string>
#include <functional>

export module Elevate.Core.Window;

import Elevate.Core.Events;
import Elevate.Core.Events.Event;

export namespace Elevate
{
	struct WindowData
	{
		std::string Title;
		unsigned int Width, Height;
		unsigned int FramebufferWidth, FramebufferHeight;
		bool Focused;
		bool VSync;

		EventCallbackFn EventCallback;
	};

	struct WindowProps
	{
		std::string Title = "Elevate Game";
		unsigned int Width = 1920;
		unsigned int Height = 1080;
		bool VSync = false;

		WindowProps() : Title("ElevateEngine Dev"), Width(1280), Height(720), VSync(false)
		{
		}

		WindowProps(const std::string& title, unsigned int width, unsigned int height, bool vsync) : Title(title), Width(width), Height(height), VSync(vsync)
		{
		}

		// To get all the revelant data from a .config file written in json
		WindowProps(const std::string appConfigFilePath);
	};

	class Window
	{
	public:
		Window() = default;
		virtual ~Window() = default;

		virtual void Init(const WindowProps& props);
		virtual void OnUpdate(bool skipEventPolling = false) = 0;

		virtual unsigned int GetWidth() const = 0;
		virtual unsigned int GetHeight() const = 0;
		inline unsigned int GetFramebufferWidth() const
		{
			return m_Data.FramebufferWidth;
		}
		inline unsigned int GetFramebufferHeight() const
		{
			return m_Data.FramebufferHeight;
		}
		virtual bool GetFocus() const = 0;

		// Window attributes
		virtual void SetEventCallback(const EventCallbackFn& callback) = 0;
		virtual void SetVSync(bool enabled) = 0;
		virtual bool IsVSync() const = 0;

		// todo let the user create this file
		static Window* Create(const WindowProps& props = WindowProps("app.config"));

		virtual double GetTime() const = 0;

		virtual void* GetNativeWindow() const = 0; // Ex: Get the GLFW window on Windows

		const WindowData& GetWindowData() const
		{
			return m_Data;
		}

		void SetWindowSize(unsigned int width, unsigned int height);
		void EventCallback(Event& event)
		{
			m_Data.EventCallback(event);
		}

	protected:
		WindowData m_Data;
	};
}

namespace Elevate
{
	Window* CreatePlatformWindow(const WindowProps& props);
}
