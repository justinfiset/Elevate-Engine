module;

#include <RmlUi/Core/RenderInterface.h>
#include <RmlUi/Core/Types.h>
#include <RmlUi/Core/Vertex.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

export module Elevate.UI.RmlUI.RenderInterface;

// Foundations
import Elevate.Foundations.Data;
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Paths;
// Renderer
import Elevate.Renderer.VertexArray;
import Elevate.Renderer.Buffers;
import Elevate.Renderer.Renderer;
import Elevate.Renderer.Shaders;
import Elevate.Renderer.Texture;

export namespace Elevate::UI
{
	class RmlRenderInterface final : public Rml::RenderInterface
	{
	public:
		RmlRenderInterface() : m_shader(CreateUIShader()), m_whiteTexture(CreateWhiteTexture())
		{
			if (!m_shader)
			{
				CoreLogger::Error("[RmlUi] UI shader is unavailable; ensure the renderer backend is registered before initializing the UI.");
			}
			SetViewport(1280, 720);
		}

		~RmlRenderInterface() override
		{
			m_geometries.clear();
			m_textures.clear();
			m_whiteTexture.reset();
			m_shader.reset();
		}

		void SetViewport(int width, int height)
		{
			m_viewportWidth = std::max(width, 1);
			m_viewportHeight = std::max(height, 1);

			// RmlUi uses a top-left origin with +Y pointing down; OpenGL uses a
			// bottom-left origin with +Y pointing up.
			m_projection = glm::mat4(1.0f);
			m_projection[0][0] = 2.0f / static_cast<float>(m_viewportWidth);
			m_projection[1][1] = -2.0f / static_cast<float>(m_viewportHeight);
			m_projection[3][0] = -1.0f;
			m_projection[3][1] = 1.0f;
			m_transform = m_projection;
		}

		Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices) override
		{
			if (vertices.empty() || indices.empty())
			{
				return 0;
			}

			// Expand RmlUi's interleaved byte colour into floats so the vertex
			// buffer uses the engine's standard Float2/Float4 layout elements.
			std::vector<UIVertex> uiVertices;
			uiVertices.reserve(vertices.size());
			for (const Rml::Vertex& v : vertices)
			{
				UIVertex out{};
				out.Position[0] = v.position.x;
				out.Position[1] = v.position.y;
				out.Color[0] = static_cast<float>(v.colour.red) / 255.0f;
				out.Color[1] = static_cast<float>(v.colour.green) / 255.0f;
				out.Color[2] = static_cast<float>(v.colour.blue) / 255.0f;
				out.Color[3] = static_cast<float>(v.colour.alpha) / 255.0f;
				out.TexCoord[0] = v.tex_coord.x;
				out.TexCoord[1] = v.tex_coord.y;
				uiVertices.push_back(out);
			}

			// The engine's IndexBuffer is 32-bit unsigned.
			std::vector<uint32_t> glIndices;
			glIndices.reserve(indices.size());
			for (int index : indices)
			{
				if (index < 0)
				{
					CoreLogger::Error("[RmlUi] Negative index in compiled geometry.");
					return 0;
				}
				glIndices.push_back(static_cast<uint32_t>(index));
			}

			std::shared_ptr<VertexBuffer> vertexBuffer(
				VertexBuffer::Create(reinterpret_cast<const std::byte*>(uiVertices.data()), static_cast<uint32_t>(uiVertices.size() * sizeof(UIVertex))));
			if (!vertexBuffer)
			{
				CoreLogger::Error("[RmlUi] Failed to create vertex buffer for geometry.");
				return 0;
			}
			vertexBuffer->SetLayout(GetVertexLayout());

			std::shared_ptr<IndexBuffer> indexBuffer(
				IndexBuffer::Create(reinterpret_cast<const std::byte*>(glIndices.data()), static_cast<uint32_t>(glIndices.size())));
			std::unique_ptr<VertexArray> vertexArray(VertexArray::Create());
			if (!indexBuffer || !vertexArray)
			{
				CoreLogger::Error("[RmlUi] Failed to create index buffer or vertex array for geometry.");
				return 0;
			}

			vertexArray->AddVertexBuffer(vertexBuffer);
			vertexArray->SetIndexBuffer(indexBuffer);

			const Rml::CompiledGeometryHandle handle = m_nextGeometryHandle++;
			m_geometries.emplace(handle, std::make_unique<CompiledGeometry>(std::move(vertexArray), std::move(vertexBuffer), std::move(indexBuffer)));
			return handle;
		}

		void RenderGeometry(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation, Rml::TextureHandle texture) override
		{
			auto it = m_geometries.find(geometry);
			if (it == m_geometries.end() || !m_shader)
			{
				return;
			}

			RenderState state;
			state.CullMode = CullFace::None;
			state.DepthTest = false;
			state.DepthWrite = false;
			// RmlUi vertex colours and font textures use premultiplied alpha.
			state.BlendMode = BlendModeType::PremultipliedAlpha;
			Renderer::PushRenderState(state);

			Renderer::BindShader(m_shader);
			m_shader->SetUniformMatrix4fv("u_Transform", m_transform);
			m_shader->SetUniform2f("u_Translate", translation.x, translation.y);

			auto textureIt = m_textures.find(texture);
			const bool hasTexture = texture != 0 && textureIt != m_textures.end() && textureIt->second;
			Renderer::BindTexture(hasTexture ? textureIt->second : m_whiteTexture, 0);
			m_shader->SetUniform1i("u_Texture", 0);
			m_shader->SetUniform1i("u_UseTexture", hasTexture ? 1 : 0);

			Renderer::DrawArray(it->second->VertexArray.get());
		}

		void ReleaseGeometry(Rml::CompiledGeometryHandle geometry) override
		{
			m_geometries.erase(geometry);
		}

		Rml::TextureHandle LoadTexture(Rml::Vector2i& texture_dimensions, const Rml::String& source) override
		{
			const std::filesystem::path resolved = PathResolver::Resolve(source);
			std::ifstream file(resolved, std::ios::binary);
			if (!file.is_open())
			{
				CoreLogger::Warn("[RmlUi] Could not open texture: {}", source);
				return 0;
			}

			const std::vector<char> bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
			if (bytes.empty())
			{
				CoreLogger::Warn("[RmlUi] Empty texture file: {}", source);
				return 0;
			}

			std::shared_ptr<Texture> texture =
				Texture::CreateFromEncodedData(reinterpret_cast<const std::byte*>(bytes.data()), bytes.size(), TextureType::Diffuse, source);
			if (!texture || texture->GetWidth() == 0 || texture->GetHeight() == 0)
			{
				CoreLogger::Error("[RmlUi] Failed to decode texture: {}", source);
				return 0;
			}

			texture_dimensions.x = static_cast<int>(texture->GetWidth());
			texture_dimensions.y = static_cast<int>(texture->GetHeight());

			const Rml::TextureHandle handle = m_nextTextureHandle++;
			m_textures.emplace(handle, std::move(texture));
			return handle;
		}

		Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> source, Rml::Vector2i source_dimensions) override
		{
			if (source.data() == nullptr || source_dimensions.x <= 0 || source_dimensions.y <= 0 ||
				static_cast<size_t>(source_dimensions.x) * static_cast<size_t>(source_dimensions.y) * 4 > source.size())
			{
				return 0;
			}

			TextureMetadata meta = TextureMetadataBuilder()
									   .Name("RmlUiGenerated")
									   .size(static_cast<uint32_t>(source_dimensions.x), static_cast<uint32_t>(source_dimensions.y))
									   .Format(TextureFormat::RGBA)
									   .Usage(TextureType::Diffuse)
									   .Source(TextureSource::Generated)
									   .State(TextureState::Loaded)
									   .Filter(TextureFilter::Linear, TextureFilter::Linear)
									   .Wrap(TextureWrap::ClampToEdge, TextureWrap::ClampToEdge)
									   .Mipmaps(false)
									   .Build();

			std::shared_ptr<Texture> texture = Texture::CreateFromData(reinterpret_cast<const std::byte*>(source.data()), meta);
			if (!texture)
			{
				CoreLogger::Error("[RmlUi] Failed to generate texture.");
				return 0;
			}

			const Rml::TextureHandle handle = m_nextTextureHandle++;
			m_textures.emplace(handle, std::move(texture));
			return handle;
		}

		void ReleaseTexture(Rml::TextureHandle texture) override
		{
			m_textures.erase(texture);
		}

		void EnableScissorRegion(bool enable) override
		{
			Renderer::SetScissorEnabled(enable);
		}

		void SetScissorRegion(Rml::Rectanglei region) override
		{
			const Rml::Vector2i position = region.Position();
			const Rml::Vector2i size = region.Size();
			const int glY = m_viewportHeight - (position.y + size.y);

			Renderer::SetScissor(position.x, glY, std::max(0, size.x), std::max(0, size.y));
		}

		void SetTransform(const Rml::Matrix4f* transform) override
		{
			if (!transform)
			{
				m_transform = m_projection;
				return;
			}

			glm::mat4 userTransform(1.0f);
			for (int row = 0; row < 4; ++row)
			{
				for (int col = 0; col < 4; ++col)
				{
					userTransform[col][row] = (*transform).GetRow(row)[col];
				}
			}
			m_transform = m_projection * userTransform;
		}

	private:
		struct UIVertex
		{
			float Position[2];
			float Color[4];
			float TexCoord[2];
		};

		struct CompiledGeometry
		{
			CompiledGeometry(std::unique_ptr<VertexArray> vao, std::shared_ptr<VertexBuffer> vbo, std::shared_ptr<IndexBuffer> ibo)
				: VertexArray(std::move(vao)), VertexBuffer(std::move(vbo)), IndexBuffer(std::move(ibo))
			{
			}

			std::unique_ptr<VertexArray> VertexArray;
			std::shared_ptr<VertexBuffer> VertexBuffer;
			std::shared_ptr<IndexBuffer> IndexBuffer;
		};

		static const BufferLayout& GetVertexLayout()
		{
			static const BufferLayout layout(
				{{EngineDataType::Float2, "a_Position"}, {EngineDataType::Float4, "a_Color"}, {EngineDataType::Float2, "a_TexCoord"}});
			return layout;
		}

		static std::shared_ptr<Shader> CreateUIShader()
		{
			const std::string header(Internal::ShaderHeader);
			constexpr const char* vertexSource = R"(
layout(location = 0) in vec2 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_TexCoord;

uniform mat4 u_Transform;
uniform vec2 u_Translate;

out vec4 v_Color;
out vec2 v_TexCoord;

void main()
{
    v_Color = a_Color;
    v_TexCoord = a_TexCoord;
    gl_Position = u_Transform * vec4(a_Position + u_Translate, 0.0, 1.0);
}
)";

			constexpr const char* fragmentSource = R"(
layout(location = 0) out vec4 FragColor;

uniform sampler2D u_Texture;
uniform int u_UseTexture;

in vec4 v_Color;
in vec2 v_TexCoord;

void main()
{
    vec4 color = v_Color;
    if (u_UseTexture != 0)
    {
        color *= texture(u_Texture, v_TexCoord);
    }
    FragColor = color;
}
)";
			return Shader::Create(header + vertexSource, header + fragmentSource);
		}

		static std::shared_ptr<Texture> CreateWhiteTexture()
		{
			constexpr std::byte white[4] = {std::byte{255}, std::byte{255}, std::byte{255}, std::byte{255}};
			TextureMetadata meta = TextureMetadataBuilder()
									   .Name("RmlUiWhite")
									   .size(1, 1)
									   .Format(TextureFormat::RGBA)
									   .Usage(TextureType::Diffuse)
									   .Source(TextureSource::Generated)
									   .State(TextureState::Loaded)
									   .Filter(TextureFilter::Linear, TextureFilter::Linear)
									   .Wrap(TextureWrap::ClampToEdge, TextureWrap::ClampToEdge)
									   .Mipmaps(false)
									   .Build();
			return Texture::CreateFromData(white, meta);
		}

		int m_viewportWidth = 1;
		int m_viewportHeight = 1;
		glm::mat4 m_projection = glm::mat4(1.0f);
		glm::mat4 m_transform = glm::mat4(1.0f);

		std::shared_ptr<Shader> m_shader;
		std::shared_ptr<Texture> m_whiteTexture;
		std::unordered_map<Rml::CompiledGeometryHandle, std::unique_ptr<CompiledGeometry>> m_geometries;
		std::unordered_map<Rml::TextureHandle, std::shared_ptr<Texture>> m_textures;
		Rml::CompiledGeometryHandle m_nextGeometryHandle = 1;
		Rml::TextureHandle m_nextTextureHandle = 1;
	};
}
