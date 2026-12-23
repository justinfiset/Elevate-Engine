#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace EL::Platform
{
	bool LaunchProcess(const std::filesystem::path& executable, const std::vector<std::string>& arguments, const std::filesystem::path& workingDirectory);
}
