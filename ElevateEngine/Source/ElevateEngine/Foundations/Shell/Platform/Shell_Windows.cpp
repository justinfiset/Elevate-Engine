module;

#ifdef EE_PLATFORM_WINDOWS
#include <filesystem>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <shellapi.h>
#endif

module Elevate.Foundations.Shell;
import :Native;

#ifdef EE_PLATFORM_WINDOWS
namespace Elevate::Shell::Native
{
	bool Open(const std::string& target)
	{
		return reinterpret_cast<INT_PTR>(ShellExecuteA(nullptr, "open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
	}

	bool OpenInFileExplorer(const std::string& target)
	{
		const std::filesystem::path path(target);

		const bool isDirectory = std::filesystem::is_directory(path);

		const std::string quotedPath = "\"" + path.string() + "\"";
		const std::string arguments = isDirectory ? quotedPath : "/select," + quotedPath;

		return reinterpret_cast<INT_PTR>(ShellExecuteA(nullptr, "open", "explorer.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL)) > 32;
	}
}
#endif