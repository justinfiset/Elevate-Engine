#ifdef EE_PLATFORM_WINDOWS

#include "../ProcessLauncher.h"

#include <Windows.h>

#include <format>
#include <string>
#include <vector>

import Elevate.Foundations.Logger;

namespace
{
	std::wstring Utf8ToWide(const std::string& value)
	{
		if (value.empty())
		{
			return {};
		}

		const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), nullptr, 0);

		if (size == 0)
		{
			return {};
		}

		std::wstring result(size, L'\0');

		MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), result.data(), size);

		return result;
	}

	std::wstring QuoteArgument(const std::wstring& argument)
	{
		std::wstring result = L"\"";
		std::size_t backslashes = 0;

		for (const wchar_t character : argument)
		{
			if (character == L'\\')
			{
				++backslashes;
				continue;
			}

			if (character == L'"')
			{
				result.append(backslashes * 2 + 1, L'\\');
				result += L'"';
			}
			else
			{
				result.append(backslashes, L'\\');
				result += character;
			}

			backslashes = 0;
		}

		result.append(backslashes * 2, L'\\');
		result += L'"';

		return result;
	}

	std::string GetWindowsErrorMessage(DWORD error)
	{
		LPSTR buffer = nullptr;

		const DWORD size = FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error,
			MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), reinterpret_cast<LPSTR>(&buffer), 0, nullptr);

		if (size == 0 || buffer == nullptr)
		{
			return std::format("Unknown Windows error ({})", error);
		}

		std::string message(buffer, size);
		LocalFree(buffer);

		return message;
	}
}

namespace EL::Platform
{
	bool LaunchProcess(const std::filesystem::path& executable, const std::vector<std::string>& arguments, const std::filesystem::path& workingDirectory)
	{
		if (!std::filesystem::exists(executable) || !std::filesystem::is_regular_file(executable))
		{
			Elevate::Logger::Error("Failed to launch process: executable does not exist or is not a file: {}", executable.string());
			return false;
		}

		if (!std::filesystem::is_directory(workingDirectory))
		{
			Elevate::Logger::Error("Failed to launch process: working directory does not exist: {}", workingDirectory.string());
			return false;
		}

		const std::wstring executablePath = executable.wstring();
		const std::wstring workingDir = workingDirectory.wstring();

		std::wstring commandLine = QuoteArgument(executablePath);

		for (const auto& argument : arguments)
		{
			const std::wstring wideArgument = Utf8ToWide(argument);

			if (!argument.empty() && wideArgument.empty())
			{
				Elevate::Logger::Error("Failed to launch process: invalid UTF-8 argument: {}", argument);
				return false;
			}

			commandLine += L" ";
			commandLine += QuoteArgument(wideArgument);
		}

		STARTUPINFOW startupInfo{};
		startupInfo.cb = sizeof(startupInfo);

		PROCESS_INFORMATION processInfo{};

		if (!CreateProcessW(executablePath.c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr, workingDir.c_str(), &startupInfo, &processInfo))
		{
			const DWORD error = GetLastError();

			Elevate::Logger::Error("CreateProcessW failed for '{}'. Error {}: {}", executable.string(), error, GetWindowsErrorMessage(error));

			Elevate::Logger::Error("Working directory: {}", workingDirectory.string());

			return false;
		}

		Elevate::Logger::Info("Successfully launched process: {} (PID: {})", executable.string(), processInfo.dwProcessId);

		CloseHandle(processInfo.hThread);
		CloseHandle(processInfo.hProcess);

		return true;
	}
}

#endif