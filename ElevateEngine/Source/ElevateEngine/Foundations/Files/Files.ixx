module;

#include <string>
#include <filesystem>

export module Elevate.Foundations.Files;

export import Elevate.Foundations.Files.FileDialog;

export namespace Elevate::Files
{
	std::string GetFileContent(std::string path);

	std::string GetFileContent(std::filesystem::path path)
	{
		return GetFileContent(path.string());
	}
}