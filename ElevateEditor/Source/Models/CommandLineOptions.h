#pragma once

#include <optional>
#include <filesystem>

namespace Elevate::Editor
{
	struct CommandLineOptions
	{
		std::optional<std::filesystem::path> projectPath;
	};
}
