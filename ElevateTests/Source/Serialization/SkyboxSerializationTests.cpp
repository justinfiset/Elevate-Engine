#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <memory>
#include <string>

import Elevate;
using namespace Elevate;

namespace
{
	std::string g_loadedSkyboxPath;
	int g_environmentLoadCount = 0;

	void TestEnvironmentLoader(Scene& scene, const std::string& skyboxPath)
	{
		(void)scene;
		g_loadedSkyboxPath = skyboxPath;
		++g_environmentLoadCount;
	}

	std::string TestEnvironmentPathGetter(const Scene& scene)
	{
		return scene.GetSkyboxPath();
	}
}

TEST_CASE("PathResolver::ToVirtualPath normalizes engine and content paths", "[Paths][VirtualPath]")
{
	const auto previousRoot = Paths::ProjectRoot();
	const auto tempRoot = std::filesystem::temp_directory_path() / "ElevateTestProjectRoot";
	Paths::SetProjectRoot(tempRoot);

	CHECK(PathResolver::ToVirtualPath(tempRoot / "Content" / "Cubemap" / "teide_reflections.sky") == "content://Cubemap/teide_reflections.sky");
	CHECK(PathResolver::ToVirtualPath(Paths::Engine() / "Cubemap" / "default.sky") == "engine://Cubemap/default.sky");
	CHECK(PathResolver::ToVirtualPath("content://Cubemap/mountain.sky") == "content://Cubemap/mountain.sky");

	Paths::SetProjectRoot(previousRoot);
}

TEST_CASE("Skybox asset JSON roundtrip preserves virtual face paths", "[Serialization][Skybox][Asset]")
{
	auto original = std::make_shared<Skybox>();
	original->SetFaces("content://Skybox/right.jpg", "content://Skybox/left.jpg", "content://Skybox/up.jpg", "content://Skybox/down.jpg",
		"content://Skybox/front.jpg", "content://Skybox/back.jpg");

	JsonSerializer serializer;
	ByteBuffer buffer;
	REQUIRE(serializer.Serialize(original->GetProperties(), buffer));

	const std::string jsonStr = ByteUtils::ToString(buffer);
	CAPTURE(jsonStr);
	CHECK(jsonStr.find("\"m_right\":\"content://Skybox/right.jpg\"") != std::string::npos);

	PropertySet deserializedProps;
	REQUIRE(serializer.Deserialize(buffer, deserializedProps));

	auto restored = std::make_shared<Skybox>();
	restored->SetFromProperties(deserializedProps);

	CHECK(restored->GetGuid() == original->GetGuid());
	CHECK(restored->GetRight() == "content://Skybox/right.jpg");
	CHECK(restored->GetLeft() == "content://Skybox/left.jpg");
	CHECK(restored->GetUp() == "content://Skybox/up.jpg");
	CHECK(restored->GetDown() == "content://Skybox/down.jpg");
	CHECK(restored->GetFront() == "content://Skybox/front.jpg");
	CHECK(restored->GetBack() == "content://Skybox/back.jpg");
}

TEST_CASE("SceneSerializer saves and loads skybox virtual path and invokes environment loader", "[Serialization][Scene][Skybox]")
{
	auto registry = std::make_shared<ComponentRegistry>();
	SceneManager sceneManager(registry);
	auto scene = sceneManager.CreateScene("SkyboxTestScene");
	scene->SetSkyboxPath("content://Cubemap/teide_reflections.sky");

	const std::filesystem::path tempScenePath = std::filesystem::temp_directory_path() / "elevate_skybox_test.eescene";
	std::filesystem::remove(tempScenePath);

	SceneSerializer::SetEnvironmentCallbacks(&TestEnvironmentLoader, &TestEnvironmentPathGetter);
	REQUIRE(SceneSerializer::SaveToFile(tempScenePath.string(), *scene));

	auto loadedScene = sceneManager.CreateScene("Empty");
	g_loadedSkyboxPath.clear();
	g_environmentLoadCount = 0;

	REQUIRE(SceneSerializer::LoadFromFile(tempScenePath.string(), *loadedScene));

	CHECK(loadedScene->GetSkyboxPath() == "content://Cubemap/teide_reflections.sky");
	CHECK(g_environmentLoadCount == 1);
	CHECK(g_loadedSkyboxPath == "content://Cubemap/teide_reflections.sky");

	SceneSerializer::SetEnvironmentCallbacks(nullptr, nullptr);
	std::filesystem::remove(tempScenePath);
}
