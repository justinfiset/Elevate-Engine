module;

#include <RmlUi/Core/Log.h>
#include <RmlUi/Core/SystemInterface.h>
#include <RmlUi/Core/Types.h>

#ifndef EE_PLATFORM_WEB
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#endif

#include <unordered_map>

export module Elevate.UI.RmlUI.SystemInterface;

import Elevate.Foundations.Time;
import Elevate.Foundations.CoreLogger;
import Elevate.Core.Window;

export namespace Elevate::UI
{
	class RmlSystemInterface : public Rml::SystemInterface
	{
	public:
		RmlSystemInterface(Window& window) : m_window(window)
		{
		}

		~RmlSystemInterface() override
		{
#ifndef EE_PLATFORM_WEB
			for (const auto& [name, cursor] : m_cursors)
			{
				if (cursor)
				{
					glfwDestroyCursor(cursor);
				}
			}
			m_cursors.clear();
#endif
		}

		double GetElapsedTime() override
		{
			return m_window.GetTime();
		}

		bool LogMessage(Rml::Log::Type type, const Rml::String& message) override
		{
			switch (type)
			{
			case Rml::Log::LT_ERROR:
			case Rml::Log::LT_ASSERT:
				CoreLogger::Error("[RmlUi] {}", message);
				break;
			case Rml::Log::LT_WARNING:
				CoreLogger::Warn("[RmlUi] {}", message);
				break;
			case Rml::Log::LT_INFO:
			case Rml::Log::LT_ALWAYS:
				CoreLogger::Info("[RmlUi] {}", message);
				break;
			case Rml::Log::LT_DEBUG:
				CoreLogger::Trace("[RmlUi] {}", message);
				break;
			default:
				break;
			}
			return true;
		}

		void SetMouseCursor(const Rml::String& cursor_name) override
		{
#ifndef EE_PLATFORM_WEB
			GLFWwindow* window = GetWindow();
			if (!window)
			{
				return;
			}

			if (cursor_name.empty() || cursor_name == "arrow")
			{
				glfwSetCursor(window, nullptr);
				return;
			}

			auto it = m_cursors.find(cursor_name);
			if (it == m_cursors.end())
			{
				int shape = GLFW_ARROW_CURSOR;
				if (cursor_name == "pointer")
					shape = GLFW_HAND_CURSOR;
				else if (cursor_name == "text")
					shape = GLFW_IBEAM_CURSOR;
				else if (cursor_name == "cross")
					shape = GLFW_CROSSHAIR_CURSOR;
				else if (cursor_name == "move" || cursor_name.rfind("rmlui-scroll", 0) == 0)
					shape = GLFW_HRESIZE_CURSOR;

				it = m_cursors.emplace(cursor_name, glfwCreateStandardCursor(shape)).first;
			}

			glfwSetCursor(window, it->second);
#endif
		}

		void SetClipboardText(const Rml::String& text) override
		{
#ifndef EE_PLATFORM_WEB
			if (GLFWwindow* window = GetWindow())
			{
				glfwSetClipboardString(window, text.c_str());
			}
#endif
		}

		void GetClipboardText(Rml::String& text) override
		{
			text.clear();
#ifndef EE_PLATFORM_WEB
			if (GLFWwindow* window = GetWindow())
			{
				if (const char* clipboard = glfwGetClipboardString(window))
				{
					text = clipboard;
				}
			}
#endif
		}

	private:
#ifndef EE_PLATFORM_WEB
		GLFWwindow* GetWindow()
		{
			return static_cast<GLFWwindow*>(m_window.GetNativeWindow());
		}

		std::unordered_map<Rml::String, GLFWcursor*> m_cursors;
#endif

		Window& m_window;
	};
}
