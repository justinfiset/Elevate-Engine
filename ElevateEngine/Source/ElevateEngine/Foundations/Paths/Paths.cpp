module;

#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

module Elevate.Foundations.Paths;

import Elevate.Foundations.CoreLogger;

namespace Elevate
{
	const std::filesystem::path Paths::ProjectRoot()
	{
		return s_projectRoot;
	}

	void Paths::SetProjectRoot(std::filesystem::path newRoot)
	{
		s_projectRoot = newRoot;
	}

	const std::filesystem::path Paths::Engine()
	{
		return EE_RESOURCE_DIR "/Engine/";
	}

	const std::filesystem::path Paths::Content()
	{
		return std::filesystem::absolute(ProjectRoot() / "Content");
	}

	const std::filesystem::path Paths::Editor()
	{
		return EE_RESOURCE_DIR "/Editor/";
	}

	std::filesystem::path PathResolver::Resolve(std::string_view virtualPath)
	{
		if (virtualPath.starts_with("engine://"))
		{
			return Paths::Engine() / virtualPath.substr(9);
		}
		else if (virtualPath.starts_with("content://"))
		{
			return Paths::Content() / virtualPath.substr(10);
		}
		else if (virtualPath.starts_with("editor://"))
		{
			return Paths::Editor() / virtualPath.substr(9);
		}
		return virtualPath;
	}

	namespace
	{
		std::string TryMakeVirtual(const std::filesystem::path& target, const std::filesystem::path& base, std::string_view prefix)
		{
			if (base.empty())
			{
				return {};
			}

			std::error_code ec;
			const std::filesystem::path absTarget = std::filesystem::absolute(target, ec).lexically_normal();
			const std::filesystem::path absBase = std::filesystem::absolute(base, ec).lexically_normal();
			if (ec)
			{
				return {};
			}

			const std::filesystem::path rel = absTarget.lexically_relative(absBase);
			if (rel.empty() || rel.native().starts_with(std::filesystem::path("..").native()))
			{
				return {};
			}

			std::string relStr = rel.generic_string();
			if (relStr == ".")
			{
				return std::string(prefix);
			}
			return std::string(prefix) + relStr;
		}
	}

	std::string PathResolver::ToVirtualPath(const std::filesystem::path& path)
	{
		const std::string raw = path.generic_string();
		if (raw.starts_with("engine://") || raw.starts_with("content://") || raw.starts_with("editor://"))
		{
			return raw;
		}

		if (auto v = TryMakeVirtual(path, Paths::Content(), "content://"); !v.empty())
		{
			return v;
		}
		if (auto v = TryMakeVirtual(path, Paths::Engine(), "engine://"); !v.empty())
		{
			return v;
		}
		if (auto v = TryMakeVirtual(path, Paths::Editor(), "editor://"); !v.empty())
		{
			return v;
		}

		return raw;
	}
}