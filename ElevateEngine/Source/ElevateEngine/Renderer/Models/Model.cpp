module;

#include <filesystem>
#include <cfloat>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/mat4x4.hpp>

module Elevate.Renderer.Models.Model;

// Foundations
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Paths;
import Elevate.Foundations.Guid;
// Core
import Elevate.Core.Assets.AssetRegistry;
// Renderer
import Elevate.Renderer.Materials.Material;
import Elevate.Renderer.Meshes.Mesh;
import Elevate.Renderer.Models.ModelAsset;
import Elevate.Renderer.Models.ModelResource;
import Elevate.Renderer.Renderer;
import Elevate.Renderer.Texture;
import Elevate.Renderer.Vertex;

namespace Elevate
{
	namespace
	{
		constexpr const char* UseMaterialValuesUniform = "useMaterialValues";
		constexpr const char* MaterialBaseColorUniform = "materialBaseColor";
		constexpr const char* MaterialRoughnessUniform = "materialRoughness";
		constexpr const char* MaterialMetallicUniform = "materialMetallic";
		constexpr const char* MaterialAOUniform = "materialAO";

		const char* GetTextureUniform(ModelTextureSlot slot)
		{
			switch (slot)
			{
			case ModelTextureSlot::Diffuse:
				return "diffuseTex";
			case ModelTextureSlot::Normal:
				return "normalTex";
			case ModelTextureSlot::AmbientOcclusion:
				return "aoTex";
			case ModelTextureSlot::Roughness:
				return "roughnessTex";
			case ModelTextureSlot::Metallic:
				return "metallicTex";
			case ModelTextureSlot::Specular:
				// The default lit shader is PBR-based and has no specular slot.
				return nullptr;
			default:
				return nullptr;
			}
		}

		void ApplyImportedMaterial(const ModelMaterial& source, Material& material)
		{
			material.Set(UseMaterialValuesUniform, 1);
			material.Set(MaterialBaseColorUniform, source.BaseColor);
			material.Set(MaterialRoughnessUniform, source.Roughness);
			material.Set(MaterialMetallicUniform, source.Metallic);
			material.Set(MaterialAOUniform, source.AmbientOcclusion);

			for (const ModelMaterialTexture& binding : source.Textures)
			{
				const char* uniform = GetTextureUniform(binding.Slot);
				if (uniform != nullptr && binding.MaterialTexture)
				{
					material.SetTexture(uniform, binding.MaterialTexture);
				}
			}
		}
	}

	Model::Model(PrimitiveType type, MaterialPtr material) : Model("", nullptr)
	{
		SetMaterial(material ? material : MaterialRegistry::GetMaterial(EE_DEFAULT_MATERIAL));

		m_primitiveType = static_cast<int>(type);
		m_modelPath.clear();
		m_modelAsset = nullptr;
		RebuildMesh();
	}

	Model::Model(std::string path, MaterialPtr material)
	{
		// todo : add a macro or const expression for the default value in asset maangers
		SetMaterial(material ? material : MaterialRegistry::GetMaterial(EE_DEFAULT_MATERIAL));

		m_primitiveType = -1;
		m_modelPath = path;
		if (!path.empty())
		{
			LoadModel(path);
		}
	}

	Model::Model(std::shared_ptr<ModelAsset> modelAsset, MaterialPtr material)
	{
		SetMaterial(material ? material : MaterialRegistry::GetMaterial(EE_DEFAULT_MATERIAL));
		SetModelAsset(std::move(modelAsset));
	}

	Model::Model(float capsuleRadius, float capsuleHalfHeight, float capsuleCenterY, MaterialPtr material)
	{
		SetMaterial(material ? material : MaterialRegistry::GetMaterial(EE_DEFAULT_MATERIAL));

		m_primitiveType = static_cast<int>(PrimitiveType::Capsule);
		m_capsuleRadius = capsuleRadius;
		m_capsuleHalfHeight = capsuleHalfHeight;
		m_capsuleCenterY = capsuleCenterY;
		m_modelPath.clear();
		m_modelAsset = nullptr;
		RebuildMesh();
	}

	void Model::SetModelAsset(std::shared_ptr<ModelAsset> modelAsset)
	{
		m_modelAsset = std::move(modelAsset);
		m_primitiveType = -1;
		m_meshLoaded = false;
		m_boundResource.reset();
		ClearImportedGeometry();
		m_batchedMesh = Mesh();

		if (m_modelAsset)
		{
			const std::filesystem::path& sourcePath = m_modelAsset->GetSourcePath();
			if (!sourcePath.empty())
			{
				m_modelPath = PathResolver::ToVirtualPath(sourcePath);
			}
		}
		else
		{
			// Clearing the asset means "no model"; don't keep a stale source path
			// that GetPersistenceData could serialize back into the scene.
			m_modelPath.clear();
		}
	}

	std::shared_ptr<ModelAsset> Model::GetModelAsset() const
	{
		return m_modelAsset.ToShared();
	}

	bool Model::GetLocalBounds(glm::vec3& min, glm::vec3& max) const
	{
		glm::vec3 boundsMin(FLT_MAX);
		glm::vec3 boundsMax(-FLT_MAX);
		bool hasGeometry = false;

		auto accumulate = [&](const Mesh& mesh)
		{
			for (const Vertex& vertex : mesh.GetData().Vertices)
			{
				boundsMin = glm::min(boundsMin, vertex.Position);
				boundsMax = glm::max(boundsMax, vertex.Position);
				hasGeometry = true;
			}
		};

		if (!m_submeshes.empty())
		{
			for (const Mesh& submesh : m_submeshes)
			{
				accumulate(submesh);
			}
		}
		else if (!m_batchedMesh.GetData().Vertices.empty())
		{
			accumulate(m_batchedMesh);
		}

		if (!hasGeometry)
		{
			min = glm::vec3(0.0f);
			max = glm::vec3(0.0f);
			return false;
		}

		min = boundsMin;
		max = boundsMax;
		return true;
	}

	void Model::RebuildMesh()
	{
		ClearImportedGeometry();

		switch (static_cast<PrimitiveType>(m_primitiveType))
		{
		case PrimitiveType::Cube:
			m_batchedMesh = Mesh::GenerateCube(1.0f);
			break;
		case PrimitiveType::UVSphere:
			m_batchedMesh = Mesh::GenerateUVSphere(1.0f, 36, 18);
			break;
		case PrimitiveType::Capsule:
			m_batchedMesh = Mesh::GenerateCapsule(m_capsuleRadius, m_capsuleHalfHeight, 16, 8, m_capsuleCenterY);
			break;
		case PrimitiveType::Cubesphere:
		case PrimitiveType::Icosphere:
		case PrimitiveType::Cylinder:
		case PrimitiveType::Plane:
			m_batchedMesh = Mesh::GeneratePlane(1.0f, 1);
			break;
		case PrimitiveType::Quad:
			m_batchedMesh = Mesh::GenerateQuad(1.0f);
			break;
		case PrimitiveType::Torus:
		default:
			break;
		}

		m_meshLoaded = true;
	}

	std::string Model::GetPersistenceData() const
	{
		// The bound asset is authoritative. m_modelPath can be stale after the
		// component's asset reference is changed through the inspector.
		std::string modelPath;

		if (m_modelAsset)
		{
			if (std::shared_ptr<ModelAsset> modelAsset = m_modelAsset.ToShared())
			{
				if (!modelAsset->GetSourcePath().empty())
				{
					modelPath = PathResolver::ToVirtualPath(modelAsset->GetSourcePath());
				}
			}
		}

		if (modelPath.empty())
		{
			// Only fall back to the cached path while the reflected reference still
			// carries a GUID (e.g. an asset that has not resolved yet). Selecting
			// "None" clears the GUID and must not be resurrected from the stale path
			// when the scene is saved before the next Render() clears it.
			if (m_modelAsset.GetGuid().IsValid())
			{
				modelPath = m_modelPath;
			}
		}

		if (m_primitiveType < 0 && modelPath.empty())
			return {};

		// Material references are serialized through the reflected m_material
		// GUID. Runtime material ids are only valid for the process that created
		// them, so writing one here would make a saved scene load a different
		// material (or the default one) in another process such as the editor.
		std::ostringstream out;
		out << m_primitiveType << ' ' << std::setprecision(9) << m_capsuleRadius << ' ' << m_capsuleHalfHeight << ' ' << m_capsuleCenterY << ' '
			<< std::quoted(modelPath);
		return out.str();
	}

	void Model::SetPersistenceData(const std::string& data)
	{
		if (data.empty())
			return;

		int primitiveType = -1;
		float radius = 0.35f;
		float halfHeight = 0.5f;
		float centerY = 0.0f;
		std::string path;
		int materialId = -1;

		std::istringstream in(data);
		in >> primitiveType >> radius >> halfHeight >> centerY >> std::quoted(path);
		if (!in)
		{
			CoreLogger::Warn("Model: failed to parse persistence data '{}'.", data);
			return;
		}

		// Older scene files do not have the trailing material id. They are still
		// handled through the reflected material GUID and its registry alias.
		const bool hasMaterialId = static_cast<bool>(in >> materialId);

		// Resolve the material before rebuilding the mesh. RebuildMesh() inserts
		// the white placeholder texture for empty meshes; applying the material
		// afterwards would bind that placeholder as a real diffuse texture and
		// hide the shader's checkerboard fallback.
		(void)m_material.get();

		// The reflected m_material GUID is the canonical reference and must win
		// over the trailing runtime id, which is only unique inside the process
		// that created it. Keep the id as a fallback for older scene files that
		// were saved before the material reference was serialized.
		if (!m_material)
		{
			MaterialPtr material = hasMaterialId ? MaterialRegistry::GetMaterial(static_cast<MaterialID>(materialId)) : nullptr;
			SetMaterial(material ? material : MaterialRegistry::GetMaterial(EE_DEFAULT_MATERIAL));
		}

		m_primitiveType = primitiveType;
		m_capsuleRadius = radius;
		m_capsuleHalfHeight = halfHeight;
		m_capsuleCenterY = centerY;
		m_modelPath = path;
		m_meshLoaded = false;

		if (m_primitiveType >= 0)
		{
			m_modelAsset = nullptr;
			m_modelPath.clear();
			RebuildMesh();
		}
		else if (!m_modelAsset)
		{
			if (!m_modelPath.empty())
			{
				LoadModel(m_modelPath);
			}
		}
		else if (std::shared_ptr<ModelAsset> modelAsset = m_modelAsset.ToShared())
		{
			if (!modelAsset->GetSourcePath().empty())
			{
				m_modelPath = PathResolver::ToVirtualPath(modelAsset->GetSourcePath());
			}
		}
	}

	void Model::SetMaterial(MaterialPtr material)
	{
		m_material = material ? material : MaterialRegistry::GetMaterial(EE_DEFAULT_MATERIAL);
	}

	void Model::LoadModel(const std::string& path)
	{
		m_modelPath = path;

		if (path.empty())
		{
			return;
		}

		const std::filesystem::path resolvedPath = PathResolver::Resolve(path);
		if (!AssetRegistry::IsPathRegistered(resolvedPath))
		{
			CoreLogger::Error("Model: source '{}' is not registered as an asset. Make sure the content directory contains the file and its metadata.", path);
			return;
		}

		const Guid guid = AssetRegistry::GetPathGuid(resolvedPath);
		std::shared_ptr<ModelAsset> modelAsset = AssetRegistry::GetAsset<ModelAsset>(guid);
		if (!modelAsset)
		{
			CoreLogger::Error("Model: could not resolve a ModelAsset for '{}'.", path);
			return;
		}

		SetModelAsset(std::move(modelAsset));
	}

	void Model::ClearImportedGeometry()
	{
		m_submeshes.clear();
		m_submeshMaterialIndices.clear();
		m_importedMaterials.clear();
	}

	bool Model::IsUsingDefaultMaterial() const
	{
		if (!m_material)
		{
			return true;
		}

		const MaterialPtr defaultMaterial = MaterialRegistry::GetMaterial(EE_DEFAULT_MATERIAL);
		return defaultMaterial && m_material == defaultMaterial;
	}

	void Model::BuildImportedMaterials(const ModelResource& resource)
	{
		m_importedMaterials.clear();
		m_importedMaterials.reserve(resource.Materials.size());

		for (const ModelMaterial& importedMaterial : resource.Materials)
		{
			// Deliberately not the shared default material: each imported model
			// owns its texture bindings, so switching assets cannot leak the
			// previous model's textures into the new one.
			auto material = std::make_shared<Material>();
			ApplyImportedMaterial(importedMaterial, *material);
			m_importedMaterials.emplace_back(MaterialPtr(std::move(material)));
		}
	}

	void Model::RefreshMeshFromAsset()
	{
		if (!m_modelAsset)
		{
			return;
		}

		std::shared_ptr<ModelAsset> modelAsset = m_modelAsset.ToShared();
		if (!modelAsset)
		{
			return;
		}

		const std::shared_ptr<const ModelResource> resource = modelAsset->GetResource();
		m_boundResource = resource;
		ClearImportedGeometry();
		m_batchedMesh = Mesh();

		if (!resource)
		{
			m_meshLoaded = false;
			return;
		}

		m_submeshes.reserve(resource->Submeshes.size());
		m_submeshMaterialIndices.reserve(resource->Submeshes.size());

		for (const ModelSubmesh& submesh : resource->Submeshes)
		{
			m_submeshes.emplace_back(submesh.Data);
			m_submeshMaterialIndices.push_back(submesh.MaterialIndex);
		}

		BuildImportedMaterials(*resource);
		m_meshLoaded = true;
	}

	void Model::Render()
	{
		// The inspector can clear the model asset reference ("None") without
		// calling SetModelAsset. Drop any geometry that was built from the
		// previously bound asset so the component stops drawing immediately.
		if (m_primitiveType < 0 && !m_modelAsset)
		{
			const bool hadGeometry = m_meshLoaded || m_boundResource != nullptr || !m_submeshes.empty() || m_batchedMesh.GetVertexArray();
			if (hadGeometry)
			{
				ClearImportedGeometry();
				m_batchedMesh = Mesh();
				m_boundResource.reset();
				m_modelPath.clear();
				m_meshLoaded = false;
			}

			return;
		}

		if (m_primitiveType < 0 && m_modelAsset)
		{
			std::shared_ptr<ModelAsset> modelAsset = m_modelAsset.ToShared();
			if (modelAsset)
			{
				// ModelAsset reimports when its settings change, which yields a new
				// resource instance. Rebuild the component mesh when that happens.
				const std::shared_ptr<const ModelResource> resource = modelAsset->GetResource();
				if (resource != m_boundResource)
				{
					RefreshMeshFromAsset();
				}
			}
		}

		if (m_primitiveType < 0 && !m_meshLoaded && m_modelAsset)
		{
			RefreshMeshFromAsset();
		}

		if (!gameObject)
		{
			return;
		}

		const glm::mat4 transform = gameObject->GenGlobalMatrix();

		if (!m_submeshes.empty())
		{
			const bool useImportedMaterials = IsUsingDefaultMaterial() && !m_importedMaterials.empty();

			for (size_t i = 0; i < m_submeshes.size(); i++)
			{
				if (!m_submeshes[i].GetVertexArray())
				{
					continue;
				}

				MaterialPtr material = m_material;
				if (useImportedMaterials)
				{
					const size_t materialIndex = m_submeshMaterialIndices[i] < m_importedMaterials.size() ? m_submeshMaterialIndices[i] : 0;
					material = m_importedMaterials[materialIndex];
				}

				if (!material)
				{
					continue;
				}

				Renderer::SubmitMesh(m_submeshes[i].GetVertexArray(), material, transform);
			}

			return;
		}

		if (!m_material || !m_batchedMesh.GetVertexArray())
		{
			return; // Nothing to draw
		}

		Renderer::SubmitMesh(m_batchedMesh.GetVertexArray(), m_material, transform);
	}

	void Model::RenderOutline(const MaterialPtr& material) const
	{
		if (!gameObject || !material)
		{
			return;
		}

		// Same early-out as Render(): no geometry, nothing to draw.
		if (m_primitiveType < 0 && !m_modelAsset && m_submeshes.empty() && !m_batchedMesh.GetVertexArray())
		{
			return;
		}

		const glm::mat4 transform = gameObject->GenGlobalMatrix();

		if (!m_submeshes.empty())
		{
			for (const Mesh& submesh : m_submeshes)
			{
				if (submesh.GetVertexArray())
				{
					Renderer::SubmitMesh(submesh.GetVertexArray(), material, transform);
				}
			}

			return;
		}

		if (m_batchedMesh.GetVertexArray())
		{
			Renderer::SubmitMesh(m_batchedMesh.GetVertexArray(), material, transform);
		}
	}
}
