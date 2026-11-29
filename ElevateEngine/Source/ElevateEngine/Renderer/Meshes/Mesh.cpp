module;

#include <memory>
#include <cmath>
#include <cstddef>
#include <stddef.h>
#include <cstdint>
#include <glm/glm.hpp>

module Elevate.Renderer.Meshes.Mesh;

import Elevate.Renderer.Texture;
import Elevate.Renderer.Buffers;

namespace Elevate
{
	MeshData::MeshData() = default;

	Mesh::Mesh() = default;

	Mesh::Mesh(const MeshData& data)
		: m_data(data)
	{
		// Creating the Layout and the VertexBuffer
		m_VertexBuffer.reset(VertexBuffer::Create(reinterpret_cast<const std::byte*>(data.Vertices.data()), (uint32_t)data.Vertices.size() * sizeof(Vertex)));
		// Creating the layout sent to the shader and the layout of the buffer
		m_VertexBuffer->SetLayout({ // The layout is based on the Vertex struct (see Vertex.h)
			{ ShaderDataType::Float3, "a_Position" },
			{ ShaderDataType::Float3, "a_Normal" },
			{ ShaderDataType::Float2, "a_TexCord" },
			{ ShaderDataType::Float3, "a_Tangent" },
			{ ShaderDataType::Float3, "a_Bitangent" }
			});

		//Creating the IndexBuffer (containing indices)
		m_IndexBuffer.reset(IndexBuffer::Create(reinterpret_cast<const std::byte*>(data.Indices.data()), (uint32_t)data.Indices.size()));

		m_VertexArray.reset(VertexArray::Create());
		m_VertexArray->AddVertexBuffer(m_VertexBuffer);
		m_VertexArray->SetIndexBuffer(m_IndexBuffer);

		m_VertexArray->Unbind();

		if (m_data.Textures.empty())
		{
			m_data.Textures.push_back(TextureManager::GetDefaultTexture());
		}
	}

	Mesh::Mesh(const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices, const std::vector<std::shared_ptr<Texture>>& textures)
		: Mesh(MeshData(vertices, indices, textures)) {
	}

	Mesh* Mesh::Create(const MeshData& data)
	{
		return new Mesh(data);
	}

	Mesh* Mesh::Create(std::vector<Vertex>& vertices, std::vector<uint32_t>& indices, std::vector<std::shared_ptr<Texture>>& textures)
	{
		return new Mesh(vertices, indices, textures);
	}

	Mesh Mesh::GenerateCube(float size)
	{
		const float halfSize = size * 0.5f;

		std::vector<Vertex> vertices;
		std::vector<uint32_t> indices;

		auto addFace = [&](glm::vec3 normal, glm::vec3 v0, glm::vec3 v1, glm::vec3 v2, glm::vec3 v3) {
			uint32_t startIndex = (uint32_t)vertices.size();

			Vertex a{ v0, normal, {0.0f, 0.0f} };
			Vertex b{ v1, normal, {1.0f, 0.0f} };
			Vertex c{ v2, normal, {1.0f, 1.0f} };
			Vertex d{ v3, normal, {0.0f, 1.0f} };

			vertices.push_back(a);
			vertices.push_back(b);
			vertices.push_back(c);
			vertices.push_back(d);

			indices.push_back(startIndex);
			indices.push_back(startIndex + 1);
			indices.push_back(startIndex + 2);
			indices.push_back(startIndex);
			indices.push_back(startIndex + 2);
			indices.push_back(startIndex + 3);
			};

		// Front (+Z)
		addFace({ 0, 0, 1 },
			{ -halfSize, -halfSize, halfSize },
			{ halfSize, -halfSize, halfSize },
			{ halfSize,  halfSize, halfSize },
			{ -halfSize,  halfSize, halfSize });

		// Back (-Z)
		addFace({ 0, 0, -1 },
			{ halfSize, -halfSize, -halfSize },
			{ -halfSize, -halfSize, -halfSize },
			{ -halfSize,  halfSize, -halfSize },
			{ halfSize,  halfSize, -halfSize });

		// Right (+X)
		addFace({ 1, 0, 0 },
			{ halfSize, -halfSize, halfSize },
			{ halfSize, -halfSize, -halfSize },
			{ halfSize,  halfSize, -halfSize },
			{ halfSize,  halfSize, halfSize });

		// Left (-X)
		addFace({ -1, 0, 0 },
			{ -halfSize, -halfSize, -halfSize },
			{ -halfSize, -halfSize, halfSize },
			{ -halfSize,  halfSize, halfSize },
			{ -halfSize,  halfSize, -halfSize });

		// Top (+Y)
		addFace({ 0, 1, 0 },
			{ -halfSize, halfSize, halfSize },
			{ halfSize,  halfSize, halfSize },
			{ halfSize,  halfSize, -halfSize },
			{ -halfSize, halfSize, -halfSize });

		// Bottom (-Y)
		addFace({ 0, -1, 0 },
			{ -halfSize, -halfSize, -halfSize },
			{ halfSize,  -halfSize, -halfSize },
			{ halfSize,  -halfSize, halfSize },
			{ -halfSize, -halfSize, halfSize });

		return Mesh(vertices, indices, {});
	}

	Mesh Mesh::GenerateUVSphere(float radius, int latitudes, int longitudes)
	{
		if (longitudes < 3) longitudes = 3;
		if (latitudes < 2) latitudes = 2;

		const float pi = std::acos(-1.0f);
		std::vector<Vertex> vertices;
		std::vector<uint32_t> indices;

		float latStep = pi / latitudes;
		float longStep = 2 * pi / longitudes;

		for (int lat = 0; lat <= latitudes; ++lat)
		{
			float phi = (pi / 2) - (lat * latStep); // From 90* down (starting from north pole basicly)
			const float xy = radius * cosf(phi);
			const float z = radius * sinf(phi);

			for (int lon = 0; lon <= longitudes; ++lon)
			{
				float theta = lon * longStep;

				Vertex v;
				v.Position = {
					xy * cosf(theta),
					xy * sinf(theta),
					z
				};
				v.TexCoords = {
					(float)lon / longitudes,
					(float)lat / latitudes
				};
				v.Normal = glm::normalize(v.Position);
				vertices.push_back(v);
			}
		}

		for (int lat = 0; lat < latitudes; ++lat)
		{
			for (int lon = 0; lon < longitudes; ++lon)
			{
				const uint32_t curr = lat * (longitudes + 1) + lon;
				const uint32_t next = curr + longitudes + 1;

				indices.insert(indices.end(), {
					curr, next, curr + 1,
					next, next + 1, curr + 1
					});
			}
		}

		return Mesh(vertices, indices, {});
	}

	Mesh Mesh::GenerateCubephere(float radius, int subdivision)
	{
		return Mesh();
	}

	Mesh Mesh::GenerateCapsule(float radius, float halfHeight, int segments, int capRings, float centerY)
	{
		if (radius <= 0.0f) radius = 0.35f;
		if (halfHeight < 0.0f) halfHeight = 0.0f;
		if (segments < 3) segments = 3;
		if (capRings < 2) capRings = 2;

		const float pi = std::acos(-1.0f);
		std::vector<Vertex> vertices;
		std::vector<uint32_t> indices;

		const uint32_t ringVertexCount = static_cast<uint32_t>(segments) + 1;
		const int ringCount = (capRings + 1) + 1 + capRings;

		auto addRing = [&](float y, float radial, float normalRadial, float normalY, float v)
		{
			for (int segment = 0; segment <= segments; ++segment)
			{
				const float theta = (2.0f * pi * segment) / segments;

				Vertex vertex;
				vertex.Position = {
					radial * cosf(theta),
					y + centerY,
					radial * sinf(theta)
				};
				vertex.Normal = {
					normalRadial * cosf(theta),
					normalY,
					normalRadial * sinf(theta)
				};
				vertex.TexCoords = {
					static_cast<float>(segment) / segments,
					v
				};

				vertices.push_back(vertex);
			}
		};

		int ring = 0;
		auto ringV = [&]() { return static_cast<float>(ring++) / (ringCount - 1); };

		// Bottom hemisphere: south pole -> equator at -halfHeight.
		for (int i = 0; i <= capRings; ++i)
		{
			const float phi = -pi * 0.5f + (pi * 0.5f) * i / capRings;
			addRing(
				-halfHeight + radius * sinf(phi),
				radius * cosf(phi),
				cosf(phi),
				sinf(phi),
				ringV()
			);
		}

		// Top edge of the cylindrical section.
		addRing(halfHeight, radius, 1.0f, 0.0f, ringV());

		// Top hemisphere: equator at +halfHeight -> north pole.
		for (int i = 1; i <= capRings; ++i)
		{
			const float phi = (pi * 0.5f) * i / capRings;
			addRing(
				halfHeight + radius * sinf(phi),
				radius * cosf(phi),
				cosf(phi),
				sinf(phi),
				ringV()
			);
		}

		for (int r = 0; r < ringCount - 1; ++r)
		{
			for (int segment = 0; segment < segments; ++segment)
			{
				const uint32_t current = r * ringVertexCount + segment;
				const uint32_t next = current + ringVertexCount;

				indices.insert(indices.end(), {
					current, next, current + 1,
					next, next + 1, current + 1
				});
			}
		}

		return Mesh(vertices, indices, {});
	}

	Mesh Mesh::GenerateQuad(float size)
	{
		float halfSize = size * 0.5f;

		std::vector<Vertex> vertices =
		{
			// Position						Normal				UV
			{{-halfSize, -halfSize, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}},
			{{ halfSize, -halfSize, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}},
			{{ halfSize,  halfSize, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}},
			{{-halfSize,  halfSize, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}}
		};

		std::vector<uint32_t> indices =
		{
			0, 1, 2,
			2, 3, 0
		};

		return Mesh(vertices, indices, {});
	}

	Mesh Mesh::GeneratePlane(float size, int resolution) {
		std::vector<Vertex> vertices;
		std::vector<uint32_t> indices;

		float step = size / resolution;
		float offset = size * 0.5f;

		for (int i = 0; i <= resolution; i++) {
			for (int j = 0; j <= resolution; j++) {
				Vertex v;
				v.Position = { j * step - offset, 0.0f, i * step - offset };
				v.Normal = { 0.0f, 1.0f, 0.0f };
				v.TexCoords = { (float)j / resolution, (float)i / resolution };
				vertices.push_back(v);
			}
		}

		for (int i = 0; i < resolution; i++) {
			for (int j = 0; j < resolution; j++) {
				int row1 = i * (resolution + 1);
				int row2 = (i + 1) * (resolution + 1);

				uint32_t v0 = row1 + j;
				uint32_t v1 = row1 + j + 1;
				uint32_t v2 = row2 + j;
				uint32_t v3 = row2 + j + 1;

				indices.push_back(v0);
				indices.push_back(v2);
				indices.push_back(v1);

				indices.push_back(v1);
				indices.push_back(v2);
				indices.push_back(v3);
			}
		}

		return Mesh(vertices, indices, {});
	}

	Mesh Mesh::CombineMeshes(std::vector<Mesh>& meshes)
	{
		size_t indexOffset = 0;

		std::vector<Vertex> vertices;
		std::vector<uint32_t> indices;
		std::vector<std::shared_ptr<Texture>> textures;

		for (const Mesh& mesh : meshes)
		{
			vertices.insert(
				vertices.end(),
				mesh.m_data.Vertices.begin(),
				mesh.m_data.Vertices.end()
			);

			for (uint32_t index : mesh.m_data.Indices)
			{
				indices.push_back(index + (uint32_t)indexOffset);
			}
			indexOffset += mesh.m_data.Vertices.size();

			for (std::shared_ptr<Texture> tex : mesh.m_data.Textures)
			{
				if (!tex)
				{
					continue;
				}

				bool found = false;
				for (std::shared_ptr<Texture> insertedTex : textures)
				{
					if (insertedTex->GetNativeHandle() == tex->GetNativeHandle())
					{
						found = true;
						break;
					}
				}

				if (!found)
				{
					textures.push_back(tex);
				}
			}
		}

		return Mesh(vertices, indices, textures);
	}
}
