module;

#define ELEVATE_GLFW_FORWARD_DECLARED
#include <memory>
#include <ctype.h>
#include <bitset>
#include <glm/glm.hpp>
#include <GLFW/glfw3.h>

#ifdef EE_PLATFORM_WEB
#include <emscripten/html5.h>
#if defined(EMSCRIPTEN_USE_PORT_CONTRIB_GLFW3) && __has_include(<GLFW/emscripten_glfw3.h>)
#include <GLFW/emscripten_glfw3.h>
#else
// Newer Emscripten versions only collect --use-port in cmdline options and apply
// it in emcc.py, which emscan-deps.py does not do. CMake therefore scans this
// file without the contrib.glfw3 include directory or its define. Declare the
// single C entry point we use so scanning succeeds; the real header is used
// whenever the port is available.
extern "C" int emscripten_glfw_make_canvas_resizable(GLFWwindow* window,
	const char* canvasResizeSelector,
	const char* handleSelector);
#endif
#endif

#include <ElevateEngine/Platform/OpenGL/Context/OpenGLContext.h>

module Elevate.Core.Window;

// Foundations
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Assert;
// Core
import Elevate.Core.Events.Event;
import Elevate.Core.Events.KeyEvent;
import Elevate.Core.Events.MouseEvent;
import Elevate.Core.Events.ApplicationEvent;
// Input
import Elevate.Input;
// Renderer
import Elevate.Renderer.Renderer;

#define ELEVATE_WINDOW_IMPLEMENTATION
#include "GlfwWindow.h"

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 5244)
#endif
#if defined(EE_PLATFORM_WINDOWS)
#include "../../Windows/WindowsWindow.h"
#elif defined(EE_PLATFORM_WEB)
#include "../../Web/WebWindow.h"
#elif defined(EE_PLATFORM_LINUX)
#include "../../Linux/LinuxWindow.h"
#else
#error "Unknown platform! Cannot create window on this platform."
#endif
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

static void Elevate_MouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
{
	auto* dataPtr = static_cast<Elevate::WindowData*>(glfwGetWindowUserPointer(window));
	if (!dataPtr)
	{
		return;
	}

	const auto mouseButton = static_cast<Elevate::MouseButton>(button);

	if (action == GLFW_PRESS)
	{
		Elevate::MouseButtonPressedEvent event(mouseButton);
		dataPtr->EventCallback(event);
	}
	else if (action == GLFW_RELEASE)
	{
		Elevate::MouseButtonReleasedEvent event(mouseButton);
		dataPtr->EventCallback(event);
	}
}

namespace Elevate
{
	static bool s_GLFWInitialized = false;

	static void GLFWErrorCallback(int error, const char* description)
	{
		CoreLogger::Error("GLFW Error: ({0}): {1}", error, description);
	}

	GlfwWindow::GlfwWindow(const WindowProps& props)
	{
		Init(props);
	}

	GlfwWindow::~GlfwWindow()
	{
		Shutdown();
	}

	double GlfwWindow::GetTime() const
	{
		return glfwGetTime();
	}

	void GlfwWindow::Init(const WindowProps& props)
	{
		Window::Init(props);

		if (!s_GLFWInitialized)
		{
			int success = glfwInit();
			Assert::That(success, "Could not initialize GLFW.");
			glfwSetErrorCallback(GLFWErrorCallback);
			s_GLFWInitialized = true;
		}

#ifdef EE_PLATFORM_WEB
		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#else
		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
		glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
		glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif

		m_Window = glfwCreateWindow((int)props.Width, (int)props.Height, m_Data.Title.c_str(), nullptr, nullptr);

		m_Context = new OpenGLContext(m_Window);
		m_Context->Init();

		int framebufferWidth = 0;
		int framebufferHeight = 0;
		glfwGetFramebufferSize(m_Window, &framebufferWidth, &framebufferHeight);
		m_Data.FramebufferWidth = framebufferWidth > 0 ? static_cast<unsigned int>(framebufferWidth) : m_Data.Width;
		m_Data.FramebufferHeight = framebufferHeight > 0 ? static_cast<unsigned int>(framebufferHeight) : m_Data.Height;

		SetVSync(props.VSync);

		// Set GLFW callbacks
		glfwSetWindowUserPointer(m_Window, &m_Data);

		glfwSetWindowSizeCallback(m_Window, [](GLFWwindow* window, int width, int height)
			{
				void* userPtr = glfwGetWindowUserPointer(window);
				WindowData* dataPtr = static_cast<WindowData*>(userPtr);
				dataPtr->Width = width;
				dataPtr->Height = height;
				WindowResizeEvent event(width, height);
				dataPtr->EventCallback(event); });

		glfwSetFramebufferSizeCallback(m_Window, [](GLFWwindow* window, int width, int height)
			{
				void* userPtr = glfwGetWindowUserPointer(window);
				WindowData* dataPtr = static_cast<WindowData*>(userPtr);

				dataPtr->FramebufferWidth = static_cast<unsigned int>(width);
				dataPtr->FramebufferHeight = static_cast<unsigned int>(height);

				FramebufferResizeEvent event(width, height);
				dataPtr->EventCallback(event); });

		glfwSetWindowCloseCallback(m_Window, [](GLFWwindow* window)
			{
				void* userPtr = glfwGetWindowUserPointer(window);
				WindowData* dataPtr = static_cast<WindowData*>(userPtr);
				WindowCloseEvent event;
				dataPtr->EventCallback(event); });

		glfwSetWindowFocusCallback(m_Window, [](GLFWwindow* window, int focused)
			{
				void* userPtr = glfwGetWindowUserPointer(window);
				WindowData* dataPtr = static_cast<WindowData*>(userPtr);
				WindowFocusEvent event(focused);
				dataPtr->EventCallback(event); });

		glfwSetKeyCallback(m_Window, [](GLFWwindow* window, int key, int scancode, int action, int mods)
			{
				void* userPtr = glfwGetWindowUserPointer(window);
				WindowData* dataPtr = static_cast<WindowData*>(userPtr);

				const auto keyCode = static_cast<Elevate::KeyCode>(key);

				switch (action)
				{
				case GLFW_PRESS:
				{
					KeyPressedEvent event(keyCode, 0);
					dataPtr->EventCallback(event);
					break;
				}
				case GLFW_RELEASE:
				{
					KeyReleasedEvent event(keyCode);
					dataPtr->EventCallback(event);
					break;
				}
				case GLFW_REPEAT:
				{
					KeyPressedEvent event(keyCode, 1);
					dataPtr->EventCallback(event);
					break;
				}
				} });

				glfwSetCharCallback(m_Window, [](GLFWwindow* window, unsigned int key)
					{
						void* userPtr = glfwGetWindowUserPointer(window);
						WindowData* dataPtr = static_cast<WindowData*>(userPtr);
						const auto keyCode = static_cast<Elevate::KeyCode>(key);
						KeyTypedEvent event(keyCode);
						dataPtr->EventCallback(event); });

				glfwSetMouseButtonCallback(m_Window, Elevate_MouseButtonCallback);

				glfwSetScrollCallback(m_Window, [](GLFWwindow* window, double xOffset, double yOffset)
					{
						void* userPtr = glfwGetWindowUserPointer(window);
						WindowData* dataPtr = static_cast<WindowData*>(userPtr);
						MouseScrolledEvent event((float)xOffset, (float)yOffset);
						dataPtr->EventCallback(event); });

				glfwSetCursorPosCallback(m_Window, [](GLFWwindow* window, double xPos, double yPos)
					{
						void* userPtr = glfwGetWindowUserPointer(window);
						WindowData* dataPtr = static_cast<WindowData*>(userPtr);
						MouseMovedEvent event((float)xPos, (float)yPos);
						dataPtr->EventCallback(event); });
	}

	void GlfwWindow::Shutdown()
	{
		glfwDestroyWindow(m_Window);
		m_Window = nullptr;

		glfwTerminate();

		delete m_Context;
	}

	void GlfwWindow::OnUpdate(bool skipEventPolling)
	{
		if (!skipEventPolling)
		{
			glfwPollEvents();
		}

		m_Context->SwapBuffers();
	}

	void GlfwWindow::SetVSync(bool enabled)
	{
		if (enabled)
			glfwSwapInterval(1);
		else
			glfwSwapInterval(0);

		m_Data.VSync = enabled;
	}

	bool GlfwWindow::IsVSync() const
	{
		return m_Data.VSync;
	}

	Window* CreatePlatformWindow(const WindowProps& props)
	{
#if defined(EE_PLATFORM_WINDOWS)
		return new WindowsWindow(props);
#elif defined(EE_PLATFORM_WEB)
		return new WebWindow(props);
#elif defined(EE_PLATFORM_LINUX)
		return new LinuxWindow(props);
#else
#error "Unknown platform! Cannot create window on this platform."
#endif
	}
}
