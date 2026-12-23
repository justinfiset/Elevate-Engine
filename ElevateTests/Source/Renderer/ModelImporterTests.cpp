#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

import Elevate;
using namespace Elevate;

namespace
{
	void AppendUint32(std::vector<std::uint8_t>& out, std::uint32_t value)
	{
		out.push_back(static_cast<std::uint8_t>(value & 0xFF));
		out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
		out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFF));
		out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFF));
	}

	void AppendFloat(std::vector<std::uint8_t>& out, float value)
	{
		std::uint32_t bits = 0;
		std::memcpy(&bits, &value, sizeof(bits));
		AppendUint32(out, bits);
	}

	std::vector<std::uint8_t> PadTo4(std::vector<std::uint8_t> bytes, std::uint8_t padding)
	{
		while (bytes.size() % 4 != 0)
		{
			bytes.push_back(padding);
		}
		return bytes;
	}

	/// Writes a binary glTF 2.0 file containing the provided JSON and binary
	/// chunk. Shared by the import tests below.
	std::filesystem::path WriteGlb(const std::filesystem::path& path, const std::string& json, const std::vector<std::uint8_t>& binary)
	{
		std::vector<std::uint8_t> jsonChunk(json.begin(), json.end());
		jsonChunk = PadTo4(std::move(jsonChunk), 0x20);

		std::vector<std::uint8_t> binChunk = PadTo4(binary, 0x00);

		const std::uint32_t totalLength = 12 + 8 + static_cast<std::uint32_t>(jsonChunk.size()) + 8 + static_cast<std::uint32_t>(binChunk.size());

		std::vector<std::uint8_t> file;
		AppendUint32(file, 0x46546C67); // "glTF"
		AppendUint32(file, 2);
		AppendUint32(file, totalLength);
		AppendUint32(file, static_cast<std::uint32_t>(jsonChunk.size()));
		AppendUint32(file, 0x4E4F534A); // "JSON"
		file.insert(file.end(), jsonChunk.begin(), jsonChunk.end());
		AppendUint32(file, static_cast<std::uint32_t>(binChunk.size()));
		AppendUint32(file, 0x004E4942); // "BIN\0"
		file.insert(file.end(), binChunk.begin(), binChunk.end());

		std::ofstream stream(path, std::ios::binary | std::ios::trunc);
		REQUIRE(stream.is_open());
		stream.write(reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size()));
		stream.close();
		return path;
	}

	std::vector<std::uint8_t> MakeTriangleBuffer()
	{
		std::vector<std::uint8_t> binChunk;
		AppendFloat(binChunk, 0.0f);
		AppendFloat(binChunk, 0.0f);
		AppendFloat(binChunk, 0.0f);
		AppendFloat(binChunk, 1.0f);
		AppendFloat(binChunk, 0.0f);
		AppendFloat(binChunk, 0.0f);
		AppendFloat(binChunk, 0.0f);
		AppendFloat(binChunk, 1.0f);
		AppendFloat(binChunk, 0.0f);
		for (std::uint16_t index : {0, 1, 2})
		{
			binChunk.push_back(static_cast<std::uint8_t>(index & 0xFF));
			binChunk.push_back(static_cast<std::uint8_t>((index >> 8) & 0xFF));
		}
		return binChunk;
	}

	/// Writes a minimal binary glTF 2.0 file (single triangle, embedded buffer).
	/// The engine previously shipped without any compiled glTF importer, so this
	/// doubles as a regression guard that .glb/.gltf sources keep importing.
	std::filesystem::path WriteMinimalGlb(const std::filesystem::path& path)
	{
		const std::string json =
			R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],"meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}],"buffers":[{"byteLength":42}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36,"target":34962},{"buffer":0,"byteOffset":36,"byteLength":6,"target":34963}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,0],"min":[0,0,0]},{"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}]})";
		return WriteGlb(path, json, MakeTriangleBuffer());
	}

	/// Writes a glTF with two primitives using two different PBR materials,
	/// mirroring the multi-part weapon models in the Sandbox project.
	std::filesystem::path WriteMultiMaterialGlb(const std::filesystem::path& path)
	{
		const std::string json =
			R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)"
			R"("meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1,"material":0},{"attributes":{"POSITION":0},"indices":1,"material":1}]}],)"
			R"("materials":[{"name":"Gold","pbrMetallicRoughness":{"baseColorFactor":[0.507068,0.258186,0.093064,1.0],"metallicFactor":0.25,"roughnessFactor":0.75}},)"
			R"({"name":"Black","pbrMetallicRoughness":{"baseColorFactor":[0.02,0.02,0.02,1.0],"metallicFactor":0.5,"roughnessFactor":0.4}}],)"
			R"("buffers":[{"byteLength":42}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36,"target":34962},{"buffer":0,"byteOffset":36,"byteLength":6,"target":34963}],)"
			R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,0],"min":[0,0,0]},{"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}]})";
		return WriteGlb(path, json, MakeTriangleBuffer());
	}
}

TEST_CASE("ModelImporter imports a binary glTF file", "[Renderer][ModelImporter][glTF]")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "elevate_model_importer_tests";
	std::filesystem::remove_all(directory);
	std::filesystem::create_directories(directory);

	const std::filesystem::path source = WriteMinimalGlb(directory / "Triangle.glb");

	ModelImportSettings settings;
	const std::shared_ptr<const ModelResource> resource = ModelImporter::Import(source, settings);

	REQUIRE(resource);
	CHECK(resource->SourcePath == source);
	REQUIRE(resource->Submeshes.size() == 1);
	CHECK(resource->Submeshes[0].Data.Vertices.size() == 3);
	CHECK(resource->Submeshes[0].Data.Indices.size() == 3);

	std::filesystem::remove_all(directory);
}

TEST_CASE("ModelImporter extracts material colors and splits submeshes per material", "[Renderer][ModelImporter][glTF]")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "elevate_model_material_tests";
	std::filesystem::remove_all(directory);
	std::filesystem::create_directories(directory);

	const std::filesystem::path source = WriteMultiMaterialGlb(directory / "MultiMaterial.glb");

	ModelImportSettings settings;
	const std::shared_ptr<const ModelResource> resource = ModelImporter::Import(source, settings);

	REQUIRE(resource);
	REQUIRE(resource->Submeshes.size() == 2);
	CHECK(resource->Submeshes[0].MaterialIndex == 0);
	CHECK(resource->Submeshes[1].MaterialIndex == 1);

	REQUIRE(resource->Materials.size() >= 2);
	CHECK(resource->Materials[0].Name == "Gold");
	CHECK(resource->Materials[0].BaseColor.r == Catch::Approx(0.507068f));
	CHECK(resource->Materials[0].BaseColor.g == Catch::Approx(0.258186f));
	CHECK(resource->Materials[0].BaseColor.b == Catch::Approx(0.093064f));
	CHECK(resource->Materials[0].Metallic == Catch::Approx(0.25f));
	CHECK(resource->Materials[0].Roughness == Catch::Approx(0.75f));

	CHECK(resource->Materials[1].Name == "Black");
	CHECK(resource->Materials[1].BaseColor.r == Catch::Approx(0.02f));
	CHECK(resource->Materials[1].Metallic == Catch::Approx(0.5f));
	CHECK(resource->Materials[1].Roughness == Catch::Approx(0.4f));

	std::filesystem::remove_all(directory);
}

TEST_CASE("ModelAsset reimports when its reflected import settings change", "[Renderer][ModelAsset]")
{
	const std::filesystem::path directory = std::filesystem::temp_directory_path() / "elevate_model_asset_tests";
	std::filesystem::remove_all(directory);
	std::filesystem::create_directories(directory);

	const std::filesystem::path source = WriteMinimalGlb(directory / "Triangle.glb");

	auto asset = std::make_shared<ModelAsset>();
	asset->SetSourcePath(source);

	const std::shared_ptr<const ModelResource> first = asset->GetResource();
	REQUIRE(first);
	CHECK(asset->GetResource() == first); // Cached while settings are unchanged.

	// Simulate the generic asset inspector, which writes through the reflected
	// field data instead of calling SetImportSettings.
	bool changed = false;
	const TypeLayout layout = asset->GetLayout();
	for (const TypeField& field : layout.GetFields())
	{
		if (field.name != "m_settings")
		{
			continue;
		}

		for (const TypeField& child : field.children)
		{
			if (child.name == "Scale")
			{
				*static_cast<float*>(const_cast<void*>(child.data)) = 2.0f;
				changed = true;
			}
		}
	}
	REQUIRE(changed);

	const std::shared_ptr<const ModelResource> second = asset->GetResource();
	REQUIRE(second);
	CHECK(second != first); // A new resource forces Model components to rebuild.

	const auto maxX = [](const ModelResource& resource)
	{
		float value = 0.0f;
		for (const ModelSubmesh& submesh : resource.Submeshes)
		{
			for (const Vertex& vertex : submesh.Data.Vertices)
			{
				value = std::max(value, vertex.Position.x);
			}
		}
		return value;
	};

	CHECK(maxX(*first) == Catch::Approx(1.0f));
	CHECK(maxX(*second) == Catch::Approx(2.0f)); // Scale setting was applied.

	std::filesystem::remove_all(directory);
}
