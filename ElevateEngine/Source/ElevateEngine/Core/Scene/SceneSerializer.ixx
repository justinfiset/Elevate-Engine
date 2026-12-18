module;

#include <string>
#include <string_view>
#include <optional>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

export module Elevate.Core.Scene:SceneSerializer;

import :Fwd;
import Elevate.Foundations.Guid;

export namespace Elevate
{
	struct EditorViewRecord
	{
		glm::vec3 Position{0.0f};
		glm::quat Rotation{1.0f, 0.0f, 0.0f, 0.0f};
	};

	class SceneSerializer
	{
	public:
		using EnvironmentLoader = void (*)(Scene& scene, const std::string& skyboxPath);
		using EnvironmentPathGetter = std::string (*)(const Scene& scene);

		static void SetEnvironmentCallbacks(EnvironmentLoader loader, EnvironmentPathGetter pathGetter);

		static bool SaveToFile(const std::string& path, const Scene& scene, const EditorViewRecord* view = nullptr);
		static bool LoadFromFile(const std::string& path, Scene& scene, std::optional<EditorViewRecord>* outView = nullptr);

		static std::optional<std::string> SerializeToMemory(const Scene& scene);
		static bool LoadFromMemory(std::string_view data, Scene& scene);

		// Destroys every object owned by the scene, leaving it empty. Used by
		// the editor's "New Scene" action.
		static void Clear(Scene& scene);

		// Applies the registered environment callbacks (lighting/skybox) to a
		// scene. An empty path clears the current skybox.
		static void ApplyEnvironment(Scene& scene, const std::string& skyboxPath);

		// Scans searchRoot recursively for a scene file whose stored scene guid matches
		// the requested one. Returns an empty string when no match is found.
		static std::string FindSceneFileByGuid(const Guid& guid, const std::string& searchRoot);
	};
}
