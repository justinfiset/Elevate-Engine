#pragma once

#ifdef EE_PLATFORM_WINDOWS
#include "Platform/GLFW/GlfwInput.h"

namespace Elevate
{
	class WindowsInput : public GlfwInput { };
}
#endif