module;

#include <string>
#include <optional>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

export module Elevate.Core.Scene:SceneSerializer;

import :Fwd;

export namespace Elevate
{
	struct EditorViewRecord
	{
		glm::vec3 Position{ 0.0f };
		glm::quat Rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
	};

	class SceneSerializer
	{
	public:
		static bool SaveToFile(const std::string& path, const Scene& scene, const EditorViewRecord* view = nullptr);
		static bool LoadFromFile(const std::string& path, Scene& scene, std::optional<EditorViewRecord>* outView = nullptr);
	};
}
