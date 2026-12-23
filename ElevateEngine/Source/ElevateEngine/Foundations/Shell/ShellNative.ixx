module;

#include <string>

export module Elevate.Foundations.Shell:Native;

namespace Elevate::Shell::Native
{
	bool Open(const std::string& target);
	bool OpenInFileExplorer(const std::string& path);
}
