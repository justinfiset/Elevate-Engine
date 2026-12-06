#ifdef EE_PLATFORM_LINUX

#define _GNU_SOURCE

#include "../ProcessLauncher.h"

#include <spawn.h>
#include <sys/wait.h>

#include <cerrno>
#include <string>
#include <thread>
#include <vector>

extern char** environ;

bool LaunchProcess(const std::filesystem::path& executable, const std::vector<std::string>& arguments, const std::filesystem::path& workingDirectory)
{
	if (!std::filesystem::exists(executable) || !std::filesystem::is_regular_file(executable))
	{
		return false;
	}

	if (!std::filesystem::is_directory(workingDirectory))
	{
		return false;
	}

	const std::string executablePath = executable.string();
	const std::string workingDir = workingDirectory.string();

	// Build argv: executable path followed by the supplied arguments.
	std::vector<std::string> argumentStorage;
	argumentStorage.reserve(arguments.size() + 1);

	argumentStorage.push_back(executablePath);

	for (const auto& argument : arguments)
	{
		argumentStorage.push_back(argument);
	}

	std::vector<char*> argv;
	argv.reserve(argumentStorage.size() + 1);

	for (auto& argument : argumentStorage)
	{
		argv.push_back(argument.data());
	}

	argv.push_back(nullptr);

	posix_spawn_file_actions_t actions;

	if (posix_spawn_file_actions_init(&actions) != 0)
	{
		return false;
	}

	const int directoryResult = posix_spawn_file_actions_addchdir_np(&actions, workingDir.c_str());

	if (directoryResult != 0)
	{
		posix_spawn_file_actions_destroy(&actions);
		return false;
	}

	pid_t processId = -1;

	const int result = posix_spawn(&processId, executablePath.c_str(), &actions, nullptr, argv.data(), environ);

	posix_spawn_file_actions_destroy(&actions);

	if (result != 0)
	{
		return false;
	}

	// Reap the child when it exits to avoid leaving a zombie process.
	try
	{
		std::thread(
			[processId]()
			{
				int status = 0;

				while (waitpid(processId, &status, 0) == -1 && errno == EINTR)
				{
				}
			})
			.detach();
	}
	catch (...)
	{
		// Avoid leaving an unreaped child if the reaper thread cannot start.
		int status = 0;

		while (waitpid(processId, &status, 0) == -1 && errno == EINTR)
		{
		}

		return false;
	}

	return true;
}

#endif // #ifdef EE_PLATFORM_LINUX
