module;

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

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
import Elevate.Renderer.Models.ModelAsset;
import Elevate.Renderer.Models.ModelResource;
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
		Model(std::shared_ptr<ModelAsset> modelAsset, MaterialPtr material = nullptr);

		~Model() override = default;

		void SetMaterial(MaterialPtr material);

		/// Binds this component to a ModelAsset. The asset owns the source GUID,
		/// import settings and the cached engine-side resource.
		void SetModelAsset(std::shared_ptr<ModelAsset> modelAsset);
		std::shared_ptr<ModelAsset> GetModelAsset() const;

		/// Local-space bounds of the geometry this component currently renders.
		/// Returns false when the component has no geometry (e.g. model "None").
		bool GetLocalBounds(glm::vec3& min, glm::vec3& max) const;

		std::string GetPersistenceData() const override;
		void SetPersistenceData(const std::string& data) override;

		void Render() override;

		/// Draws the geometry with another material (editor selection outline).
		void RenderOutline(const MaterialPtr& material) const;

		// Capsule-specific constructor: dimensions match Elevate::CapsuleShape.
		Model(float capsuleRadius, float capsuleHalfHeight, float capsuleCenterY = 0.0f, MaterialPtr material = nullptr);

	private:
		void RebuildMesh();
		void LoadModel(const std::string& path);
		void RefreshMeshFromAsset();
		void BuildImportedMaterials(const ModelResource& resource);
		bool IsUsingDefaultMaterial() const;
		void ClearImportedGeometry();

	private:
		EEObjectPtr<Material> m_material;
		PROPERTY(m_material);

		EEObjectPtr<ModelAsset> m_modelAsset;
		PROPERTY(m_modelAsset);

		Mesh m_batchedMesh;

		// Imported models are split into one draw per imported material. Runtime
		// materials are owned here (not the shared default material) so swapping
		// model assets cannot leave another model's textures bound.
		std::vector<Mesh> m_submeshes;
		std::vector<std::uint32_t> m_submeshMaterialIndices;
		std::vector<MaterialPtr> m_importedMaterials;

		// Non-reflected source description used to rebuild m_batchedMesh after load.
		int m_primitiveType = -1;
		float m_capsuleRadius = 0.35f;
		float m_capsuleHalfHeight = 0.5f;
		float m_capsuleCenterY = 0.0f;
		std::string m_modelPath;
		bool m_meshLoaded = false;

		// Resource instance m_batchedMesh was built from. Comparing it each frame
		// lets the component react when the asset reimports (for example after its
		// import settings are edited) or when the referenced asset is swapped.
		std::shared_ptr<const ModelResource> m_boundResource;

		END_COMPONENT();
	};
}
