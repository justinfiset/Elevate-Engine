module;

#include <string>

export module Elevate.Core.Scene:SceneSerializer;

import :Fwd;

export namespace Elevate
{
	class SceneSerializer
	{
	public:
		static bool SaveToFile(const std::string& path, const Scene& scene);
		static bool LoadFromFile(const std::string& path, Scene& scene);
	};
}
