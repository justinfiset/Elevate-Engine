#include "ProcessLauncher.h"
#include "Platform/ProcessLauncherPlatform.h"

bool ProcessLauncher::Launch(const std::filesystem::path& executable, const std::vector<std::string>& arguments, const std::filesystem::path& workingDirectory)
{
	return EL::Platform::LaunchProcess(executable, arguments, workingDirectory);
}
