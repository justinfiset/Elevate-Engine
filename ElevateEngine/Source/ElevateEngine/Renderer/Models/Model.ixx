module;

#include <memory>
#include <mutex>
#include <vector>
#include <string>
#include <filesystem>

// Opaque Assimp declarations live in a header so the global module fragment
// contains only preprocessor directives. Including the real Assimp headers
// here would expose TU-local inline helpers on GCC.
#include "AssimpForward.h"
#include "Reflection.h"

export module Elevate.Renderer.Models.Model;

// Foundations
import Elevate.Foundations.Services;
import Elevate.Foundations.Tasks;
// Core
import Elevate.Core.Scene;
// Renderer
import Elevate.Renderer.Texture;
import Elevate.Renderer.Buffers;
import Elevate.Renderer.Materials.Material;
import Elevate.Renderer.Meshes.Mesh;
import Elevate.Renderer.Vertex;

export namespace Elevate
{
	class Model : public Component
	{
	public:
		BEGIN_COMPONENT(Model);
		EECATEGORY("Rendering");

		Model() = default;
		Model(PrimitiveType type, MaterialPtr material = nullptr);
		Model(std::string path, MaterialPtr material = nullptr);

		~Model();

		void SetMaterial(MaterialPtr material);

		std::string GetPersistenceData() const override;
		void SetPersistenceData(const std::string& data) override;

		void Render() override;

		// Capsule-specific constructor: dimensions match Elevate::CapsuleShape.
		Model(float capsuleRadius, float capsuleHalfHeight, float capsuleCenterY = 0.0f, MaterialPtr material = nullptr);

	private:
		void RebuildMesh();
		void LoadModel(const std::string& path);
		static bool ParseModel(const std::filesystem::path& path, MeshData& data);
		static void ProcessNode(std::string basePath, aiNode* node, const aiScene* scene, MeshData& data);
		static void ProcessMesh(std::string basePath, aiMesh* mesh, const aiScene* scene, MeshData& data);
		static void ExtractMeshVertex(aiMesh* mesh, Vertex& vertex, int index);
		static void LoadMaterialTextures(std::string basePath, aiMaterial* mat, unsigned int type, TextureType texType, MeshData& data);

		void PublishModel(std::string directory, const MeshData& data);

	private:
		std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);

		EEObjectPtr<Material> m_material;
		PROPERTY(m_material);

		Mesh m_batchedMesh;
		std::string m_Directory;

		// Non-reflected source description used to rebuild m_batchedMesh after load.
		int m_primitiveType = -1;
		float m_capsuleRadius = 0.35f;
		float m_capsuleHalfHeight = 0.5f;
		float m_capsuleCenterY = 0.0f;
		std::string m_modelPath;

		END_COMPONENT();
	};
}