#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>

import Elevate;
using namespace Elevate;

namespace
{
	std::filesystem::path MakeSidecarTestDirectory()
	{
		const std::filesystem::path directory = std::filesystem::temp_directory_path() / "elevate_sidecar_tests";
		std::filesystem::remove_all(directory);
		std::filesystem::create_directories(directory);
		return directory;
	}

	void WriteTextFile(const std::filesystem::path& path, const std::string& content)
	{
		std::ofstream file(path, std::ios::binary | std::ios::trunc);
		REQUIRE(file.is_open());
		file << content;
		file.close();
	}
}

TEST_CASE("AssetSidecar roundtrips guid, source and import settings", "[Serialization][AssetSidecar]")
{
	const std::filesystem::path directory = MakeSidecarTestDirectory();
	const std::filesystem::path sidecarPath = directory / "Robot.eemodel";

	ModelImportSettings settings;
	settings.GenerateNormals = false;
	settings.GenerateTangents = false;
	settings.ImportMaterials = false;
	settings.ImportTextures = false;
	settings.Scale = 2.5f;

	SidecarData data;
	data.AssetGuid = Guid::New();
	data.AssetType = "Model";
	data.SourcePath = "content://Models/Robot.glb";
	data.Settings = settings.GetProperties();

	std::string error;
	REQUIRE(AssetSidecar::Save(sidecarPath, data, &error));

	SidecarData loaded;
	REQUIRE(AssetSidecar::Load(sidecarPath, loaded, &error) == SidecarLoadResult::Loaded);
	CHECK(loaded.Version == SidecarData::CurrentVersion);
	CHECK(loaded.AssetGuid == data.AssetGuid);
	CHECK(loaded.AssetType == "Model");
	CHECK(loaded.SourcePath == "content://Models/Robot.glb");

	ModelImportSettings restored;
	restored.SetFromProperties(loaded.Settings);
	CHECK(restored == settings);

	std::filesystem::remove_all(directory);
}

TEST_CASE("AssetSidecar reports missing, malformed and unsupported files", "[Serialization][AssetSidecar]")
{
	const std::filesystem::path directory = MakeSidecarTestDirectory();
	std::string error;

	SidecarData data;
	CHECK(AssetSidecar::Load(directory / "Missing.eemodel", data, &error) == SidecarLoadResult::Missing);

	const std::filesystem::path malformedPath = directory / "Malformed.eemodel";
	WriteTextFile(malformedPath, "{ not json");
	CHECK(AssetSidecar::Load(malformedPath, data, &error) == SidecarLoadResult::Malformed);
	CHECK_FALSE(error.empty());

	const std::filesystem::path futurePath = directory / "Future.eemodel";
	WriteTextFile(
		futurePath, R"({"version":999,"guid":"88c2cd03-65d7-4ac1-a152-cf7e9be426ae","assetType":"Model","source":"content://Models/Robot.glb","settings":{}})");
	CHECK(AssetSidecar::Load(futurePath, data, &error) == SidecarLoadResult::UnsupportedVersion);

	std::filesystem::remove_all(directory);
}

TEST_CASE("AssetSidecar refuses to save without a valid guid or type", "[Serialization][AssetSidecar]")
{
	const std::filesystem::path directory = MakeSidecarTestDirectory();
	const std::filesystem::path sidecarPath = directory / "Invalid.eemodel";

	SidecarData data;
	data.AssetType = "Model";

	std::string error;
	CHECK_FALSE(AssetSidecar::Save(sidecarPath, data, &error));
	CHECK_FALSE(error.empty());
	CHECK_FALSE(std::filesystem::exists(sidecarPath));

	data.AssetGuid = Guid::New();
	data.AssetType.clear();
	CHECK_FALSE(AssetSidecar::Save(sidecarPath, data, &error));
	CHECK_FALSE(std::filesystem::exists(sidecarPath));

	std::filesystem::remove_all(directory);
}
