module;

#include <algorithm>
#include <cctype>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>

export module Elevate.Editor.Systems.AssetOpenSystem;

#ifdef EE_EDITOR_BUILD

export namespace Elevate::Editor
{
	using AssetOpenHandler = std::function<bool(const std::string& path)>;

	// Gives editor-owned file types a chance to handle a double click before
	// the asset browser falls back to the operating system's default opener.
	class AssetOpenSystem
	{
	public:
		static AssetOpenSystem& Get()
		{
			static AssetOpenSystem instance;
			return instance;
		}

		static void RegisterHandler(const std::string& extension, AssetOpenHandler handler)
		{
			if (!handler)
			{
				return;
			}

			Get().m_handlers[Normalize(extension)] = std::move(handler);
		}

		static bool TryOpen(const std::string& path, const std::string& extension)
		{
			const std::string key = Normalize(extension);
			AssetOpenSystem& system = Get();
			const auto it = system.m_handlers.find(key);
			if (it == system.m_handlers.end())
			{
				return false;
			}

			return it->second(path);
		}

	private:
		static std::string Normalize(std::string extension)
		{
			while (!extension.empty() && extension.front() == '.')
			{
				extension.erase(extension.begin());
			}

			std::transform(extension.begin(), extension.end(), extension.begin(),
				[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return extension;
		}

		std::unordered_map<std::string, AssetOpenHandler> m_handlers;
	};
}

#endif
