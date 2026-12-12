module;

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

export module Elevate.Renderer.Models.ModelResource;

import Elevate.Renderer.Meshes.Mesh;
import Elevate.Renderer.Texture;

export namespace Elevate
{
	/// Texture slots the engine's default lit shader understands.
	enum class ModelTextureSlot : std::uint8_t
	{
		Diffuse,
		Normal,
		AmbientOcclusion,
		Roughness,
		Metallic,
		Specular
	};

	struct ModelMaterialTexture
	{
		ModelTextureSlot Slot = ModelTextureSlot::Diffuse;
		std::shared_ptr<Texture> MaterialTexture;
	};

	/// Engine-owned description of an imported material. Keeping this free of
	/// Assimp types lets the renderer build runtime materials without knowing
	/// which importer produced the model.
	struct ModelMaterial
	{
		std::string Name;
		glm::vec3 BaseColor{1.0f};
		float Roughness = 0.65f;
		float Metallic = 0.0f;
		float AmbientOcclusion = 1.0f;
		std::vector<ModelMaterialTexture> Textures;
	};

	/// One drawable chunk of an imported model plus the material it uses.
	struct ModelSubmesh
	{
		MeshData Data;
		std::uint32_t MaterialIndex = 0;
	};

	/// Engine-owned result of importing a model source. No Assimp types cross
	/// this boundary.
	struct ModelResource
	{
		std::vector<ModelSubmesh> Submeshes;
		std::vector<ModelMaterial> Materials;
		std::filesystem::path SourcePath;
	};
}
