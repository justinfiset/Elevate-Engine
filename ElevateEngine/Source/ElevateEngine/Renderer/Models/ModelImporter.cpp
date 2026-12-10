
module;

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

#include <assimp/material.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/Importer.hpp>

module Elevate.Renderer.Models.ModelImporter;

import Elevate.Foundations.CoreLogger;
import Elevate.Renderer.Meshes.Mesh;
import Elevate.Renderer.Models.ModelImportSettings;
import Elevate.Renderer.Models.ModelResource;
import Elevate.Renderer.Texture;
import Elevate.Renderer.Vertex;

namespace Elevate
{
	namespace
	{
		void ExtractMeshVertex(const aiMesh* mesh, Vertex& vertex, unsigned int index, float scale)
		{
			vertex.Position = glm::vec3(mesh->mVertices[index].x, mesh->mVertices[index].y, mesh->mVertices[index].z) * scale;

			if (mesh->mNormals)
			{
				vertex.Normal = glm::vec3(mesh->mNormals[index].x, mesh->mNormals[index].y, mesh->mNormals[index].z);
			}
			else
			{
				vertex.Normal = glm::vec3(0.0f);
			}

			if (mesh->mTextureCoords[0])
			{
				vertex.TexCoords = glm::vec2(mesh->mTextureCoords[0][index].x, mesh->mTextureCoords[0][index].y);
			}
			else
			{
				vertex.TexCoords = glm::vec2(0.0f);
			}

			if (mesh->mTangents)
			{
				vertex.Tangent = glm::vec3(mesh->mTangents[index].x, mesh->mTangents[index].y, mesh->mTangents[index].z);
			}
			else
			{
				vertex.Tangent = glm::vec3(0.0f);
			}

			if (mesh->mBitangents)
			{
				vertex.Bitangent = glm::vec3(mesh->mBitangents[index].x, mesh->mBitangents[index].y, mesh->mBitangents[index].z);
			}
			else
			{
				vertex.Bitangent = glm::vec3(0.0f);
			}
		}

		std::shared_ptr<Texture> LoadEmbeddedTexture(const aiTexture* embeddedTexture, const std::string& textureName, TextureType usage)
		{
			if (embeddedTexture == nullptr || embeddedTexture->pcData == nullptr)
			{
				CoreLogger::Warn("ModelImporter: embedded texture '{}' has no data.", textureName);
				return nullptr;
			}

			if (embeddedTexture->mHeight == 0)
			{
				return Texture::CreateFromEncodedData(reinterpret_cast<const std::byte*>(embeddedTexture->pcData), embeddedTexture->mWidth, usage, textureName);
			}

			const size_t pixelCount = static_cast<size_t>(embeddedTexture->mWidth) * static_cast<size_t>(embeddedTexture->mHeight);

			std::vector<unsigned char> pixels(pixelCount * 4);

			for (size_t i = 0; i < pixelCount; i++)
			{
				const aiTexel& texel = embeddedTexture->pcData[i];

				pixels[i * 4 + 0] = texel.r;
				pixels[i * 4 + 1] = texel.g;
				pixels[i * 4 + 2] = texel.b;
				pixels[i * 4 + 3] = texel.a;
			}

			TextureMetadata metadata = TextureMetadataBuilder()
										   .Name(textureName)
										   .Path("")
										   .size(embeddedTexture->mWidth, embeddedTexture->mHeight)
										   .Format(TextureFormat::RGBA)
										   .Usage(usage)
										   .Source(TextureSource::Generated)
										   .State(TextureState::Loaded)
										   .Build();

			return Texture::CreateFromData(reinterpret_cast<const std::byte*>(pixels.data()), metadata);
		}

		std::shared_ptr<Texture> LoadTexture(const std::string& basePath, const aiScene* scene, aiMaterial* material, aiTextureType type, TextureType usage)
		{
			if (material->GetTextureCount(type) == 0)
			{
				return nullptr;
			}

			aiString textureName;

			if (material->GetTexture(type, 0, &textureName) != AI_SUCCESS)
			{
				return nullptr;
			}

			const std::filesystem::path rawTexturePath(textureName.C_Str());

			if (rawTexturePath.empty())
			{
				return nullptr;
			}

			const std::string rawTexture = rawTexturePath.string();

			if (!rawTexture.empty() && rawTexture.front() == '*')
			{
				return LoadEmbeddedTexture(scene->GetEmbeddedTexture(rawTexture.c_str()), rawTexture, usage);
			}

			std::error_code existsError;
			std::string resolvedTexturePath;

			if (rawTexturePath.is_absolute() || std::filesystem::exists(rawTexturePath, existsError))
			{
				resolvedTexturePath = rawTexturePath.lexically_normal().string();
			}
			else
			{
				resolvedTexturePath = (std::filesystem::path(basePath) / rawTexturePath).lexically_normal().string();
			}

			return Texture::CreateFromFile(resolvedTexturePath, usage);
		}

		glm::vec3 ReadMaterialColor(aiMaterial* material)
		{
			aiColor4D color;

			if (material->Get(AI_MATKEY_BASE_COLOR, color) == AI_SUCCESS)
			{
				return glm::vec3(color.r, color.g, color.b);
			}

			if (material->Get(AI_MATKEY_COLOR_DIFFUSE, color) == AI_SUCCESS)
			{
				return glm::vec3(color.r, color.g, color.b);
			}

			return glm::vec3(1.0f);
		}

		ModelMaterial BuildMaterial(const std::string& basePath, const aiScene* scene, aiMaterial* material, const ModelImportSettings& settings)
		{
			ModelMaterial result;
			result.BaseColor = ReadMaterialColor(material);

			aiString materialName;

			if (material->Get(AI_MATKEY_NAME, materialName) == AI_SUCCESS)
			{
				result.Name = materialName.C_Str();
			}

			float value = 0.0f;

			if (material->Get(AI_MATKEY_ROUGHNESS_FACTOR, value) == AI_SUCCESS)
			{
				result.Roughness = std::clamp(value, 0.0f, 1.0f);
			}
			else if (material->Get(AI_MATKEY_SHININESS, value) == AI_SUCCESS && value > 0.0f)
			{
				result.Roughness = std::clamp(std::sqrt(2.0f / (value + 2.0f)), 0.0f, 1.0f);
			}

			if (material->Get(AI_MATKEY_METALLIC_FACTOR, value) == AI_SUCCESS)
			{
				result.Metallic = std::clamp(value, 0.0f, 1.0f);
			}

			if (!settings.ImportTextures)
			{
				return result;
			}

			const auto addFirstTexture = [&](std::initializer_list<aiTextureType> types, ModelTextureSlot slot, TextureType usage)
			{
				for (const aiTextureType type : types)
				{
					std::shared_ptr<Texture> texture = LoadTexture(basePath, scene, material, type, usage);

					if (texture)
					{
						result.Textures.push_back(ModelMaterialTexture{slot, std::move(texture)});
						return;
					}
				}
			};

			addFirstTexture({aiTextureType_BASE_COLOR, aiTextureType_DIFFUSE}, ModelTextureSlot::Diffuse, TextureType::Diffuse);

			addFirstTexture({aiTextureType_NORMALS, aiTextureType_HEIGHT}, ModelTextureSlot::Normal, TextureType::Normal);

			addFirstTexture({aiTextureType_AMBIENT_OCCLUSION, aiTextureType_LIGHTMAP, aiTextureType_AMBIENT}, ModelTextureSlot::AmbientOcclusion,
				TextureType::AmbientOcclusion);

			addFirstTexture({aiTextureType_DIFFUSE_ROUGHNESS}, ModelTextureSlot::Roughness, TextureType::Diffuse);

			addFirstTexture({aiTextureType_METALNESS}, ModelTextureSlot::Metallic, TextureType::Specular);

			addFirstTexture({aiTextureType_SPECULAR}, ModelTextureSlot::Specular, TextureType::Specular);

			return result;
		}

		void ProcessMesh(const aiMesh* mesh, ModelSubmesh& submesh, float scale)
		{
			MeshData& data = submesh.Data;

			const uint32_t offset = static_cast<uint32_t>(data.Vertices.size());

			for (unsigned int i = 0; i < mesh->mNumVertices; i++)
			{
				Vertex vertex;
				ExtractMeshVertex(mesh, vertex, i, scale);
				data.Vertices.emplace_back(vertex);
			}

			for (unsigned int i = 0; i < mesh->mNumFaces; i++)
			{
				const aiFace& face = mesh->mFaces[i];

				for (unsigned int j = 0; j < face.mNumIndices; j++)
				{
					data.Indices.emplace_back(static_cast<uint32_t>(face.mIndices[j]) + offset);
				}
			}
		}

		void ProcessNode(const aiNode* node, const aiScene* scene, const ModelImportSettings& settings, std::vector<ModelSubmesh>& submeshes)
		{
			for (unsigned int i = 0; i < node->mNumMeshes; i++)
			{
				const aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];

				ModelSubmesh submesh;
				submesh.MaterialIndex = mesh->mMaterialIndex;

				ProcessMesh(mesh, submesh, settings.Scale);

				submeshes.emplace_back(std::move(submesh));
			}

			for (unsigned int i = 0; i < node->mNumChildren; i++)
			{
				ProcessNode(node->mChildren[i], scene, settings, submeshes);
			}
		}
	}

	std::shared_ptr<ModelResource> ModelImporter::Import(const std::filesystem::path& sourcePath, const ModelImportSettings& settings)
	{
		unsigned int flags = aiProcess_Triangulate | aiProcess_ImproveCacheLocality | aiProcess_PreTransformVertices | aiProcess_RemoveComponent;

		if (settings.GenerateNormals)
		{
			flags |= aiProcess_GenNormals;
		}

		if (settings.GenerateTangents)
		{
			flags |= aiProcess_CalcTangentSpace;
		}

		Assimp::Importer importer;

		importer.SetPropertyInteger(AI_CONFIG_PP_RVC_FLAGS, aiComponent_BONEWEIGHTS);

		const aiScene* scene = importer.ReadFile(sourcePath.string(), flags);

		if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode)
		{
			CoreLogger::Error("ModelImporter: failed to import '{}': {}", sourcePath.string(), importer.GetErrorString());

			return nullptr;
		}

		CoreLogger::Info("Model loaded successfully: {}", sourcePath.string());
		CoreLogger::Info("Meshes: {}", scene->mNumMeshes);
		CoreLogger::Info("Materials: {}", scene->mNumMaterials);
		CoreLogger::Info("Animations: {}", scene->mNumAnimations);
		CoreLogger::Info("Textures: {}", scene->mNumTextures);

		for (unsigned int i = 0; i < scene->mNumMeshes; i++)
		{
			const aiMesh* mesh = scene->mMeshes[i];

			CoreLogger::Info("Mesh {} '{}': Vertices={}, Faces={}, Bones={}, Material={}", i, mesh->mName.C_Str(), mesh->mNumVertices, mesh->mNumFaces,
				mesh->mNumBones, mesh->mMaterialIndex);

			if (mesh->mNumVertices > 0)
			{
				glm::vec3 minBounds(mesh->mVertices[0].x, mesh->mVertices[0].y, mesh->mVertices[0].z);

				glm::vec3 maxBounds = minBounds;

				for (unsigned int j = 1; j < mesh->mNumVertices; j++)
				{
					const glm::vec3 position(mesh->mVertices[j].x, mesh->mVertices[j].y, mesh->mVertices[j].z);

					minBounds = glm::min(minBounds, position);
					maxBounds = glm::max(maxBounds, position);
				}

				CoreLogger::Info("  Bounds: min=({}, {}, {}), max=({}, {}, {})", minBounds.x, minBounds.y, minBounds.z, maxBounds.x, maxBounds.y, maxBounds.z);
			}
		}

		auto resource = std::make_shared<ModelResource>();
		resource->SourcePath = sourcePath;

		const std::string basePath = sourcePath.parent_path().string();

		if (settings.ImportMaterials)
		{
			resource->Materials.resize(scene->mNumMaterials);

			for (unsigned int i = 0; i < scene->mNumMaterials; i++)
			{
				resource->Materials[i] = BuildMaterial(basePath, scene, scene->mMaterials[i], settings);
			}
		}

		ProcessNode(scene->mRootNode, scene, settings, resource->Submeshes);

		size_t vertexCount = 0;
		size_t indexCount = 0;

		for (const ModelSubmesh& submesh : resource->Submeshes)
		{
			vertexCount += submesh.Data.Vertices.size();
			indexCount += submesh.Data.Indices.size();
		}

		CoreLogger::Info("Imported geometry: {} submeshes, {} vertices, {} indices", resource->Submeshes.size(), vertexCount, indexCount);

		if (vertexCount == 0 || indexCount == 0)
		{
			CoreLogger::Error("ModelImporter: '{}' contains no geometry.", sourcePath.string());

			return nullptr;
		}

		return resource;
	}
}
