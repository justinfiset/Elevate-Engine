#pragma once

#include <filesystem>
#include <string>
#include <vector>

#if !defined(EE_PLATFORM_WINDOWS) && !defined(EE_PLATFORM_LINUX) && !defined(EE_PLATFORM_WEB)
#error Unsupported platform
#endif

class ProcessLauncher
{
public:
	static bool Launch(const std::filesystem::path& executable, const std::vector<std::string>& arguments, const std::filesystem::path& workingDirectory);
};
