module;

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include <glm/vec4.hpp>
#include <glm/vec3.hpp>

export module Elevate.Renderer.Texture:Texture;

import :TextureMetadata;

export namespace Elevate
{
	class Texture
	{
	public:
		virtual ~Texture() = default;

		inline void SetData(unsigned char* data, TextureMetadata& meta)
		{
			m_meta = meta;
			SetDataImpl(data);
		}

		virtual void* GetNativeHandle() const = 0; // Return a handle to the texture differs from the backend

		inline bool IsTextureLoaded() const
		{
			return m_meta.State == TextureState::Loaded;
		}
		bool MatchesPath(std::string pathToMatch);

		static std::shared_ptr<Texture> CreateFromFile(const std::string& path, TextureType usage = TextureType::Diffuse);
		static std::shared_ptr<Texture> CreateFromFile(const std::string& path, const TextureMetadata& metadata);
		static std::shared_ptr<Texture> CreateFromColor(const glm::vec3& color, const std::string& name, uint32_t width = 1, uint32_t height = 1);
		static std::shared_ptr<Texture> CreateFromColor(const glm::vec4& color, const std::string& name, uint32_t width = 1, uint32_t height = 1);

		/// Decodes an encoded image (PNG/JPEG/...) held in memory. Used for
		/// textures embedded in model files such as .glb.
		static std::shared_ptr<Texture> CreateFromEncodedData(
			const std::byte* data, size_t size, TextureType usage = TextureType::Diffuse, const std::string& name = {});
		using DataFactory = std::function<std::shared_ptr<Texture>(const std::byte*, TextureMetadata&)>;

		static void SetDataFactory(DataFactory factory)
		{
			s_dataFactory = factory;
		}

		static std::shared_ptr<Texture> CreateFromData(const std::byte* data, TextureMetadata& metadata)
		{
			return s_dataFactory ? s_dataFactory(data, metadata) : nullptr;
		}

		// NOT ALL GETTERS BUT THE MOST USED
		inline const std::string& GetName() const
		{
			return m_meta.Name;
		}
		inline const std::string& GetPath() const
		{
			return m_meta.Path;
		}
		inline const uint32_t GetWidth() const
		{
			return m_meta.Width;
		}
		inline const uint32_t GetHeight() const
		{
			return m_meta.Height;
		}
		inline const TextureType GetUsage() const
		{
			return m_meta.Usage;
		}

		inline const TextureMetadata& GetMetadata() const
		{
			return m_meta;
		}

		virtual void Bind(uint32_t index = 0) = 0;
		virtual void Unbind() = 0;

	protected:
		Texture() = default;
		Texture(TextureMetadata meta) : m_meta(meta)
		{
		}

		virtual void SetDataImpl(const void* data) = 0;

	protected:
		TextureMetadata m_meta;

	private:
		inline static DataFactory s_dataFactory = nullptr;
	};
}