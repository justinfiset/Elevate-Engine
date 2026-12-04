#pragma once
#ifdef EE_PLATFORM_WEB

#include "../Shared/GLFW/GlfwWindow.h"

namespace Elevate
{
	class WebWindow : public GlfwWindow
	{
	public:
		WebWindow(const WindowProps& props)
		{
			Init(props);
		}

		void Init(const WindowProps& props) override
		{
			double cssWidth = 0.0;
			double cssHeight = 0.0;

			if (emscripten_get_element_css_size("#canvas", &cssWidth, &cssHeight) != EMSCRIPTEN_RESULT_SUCCESS
				|| cssWidth <= 0.0
				|| cssHeight <= 0.0)
			{
				cssWidth = static_cast<double>(props.Width);
				cssHeight = static_cast<double>(props.Height);
			}

			WindowProps webProps(
				props.Title,
				static_cast<unsigned int>(cssWidth),
				static_cast<unsigned int>(cssHeight),
				props.VSync
			);

			GlfwWindow::Init(webProps);

			auto* window = static_cast<GLFWwindow*>(GetNativeWindow());

			emscripten_glfw_make_canvas_resizable(window, "window", nullptr);

			// Synchronize the initial framebuffer dimensions with the canvas.
			glfwPollEvents();

			int windowWidth = 0;
			int windowHeight = 0;
			glfwGetWindowSize(window, &windowWidth, &windowHeight);

			int framebufferWidth = 0;
			int framebufferHeight = 0;
			glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);

			CoreLogger::Info(
				"Web window initialized: CSS={}x{}, GLFW={}x{}, framebuffer={}x{}",
				cssWidth,
				cssHeight,
				windowWidth,
				windowHeight,
				framebufferWidth,
				framebufferHeight
			);
		}
	};
}

#endif
