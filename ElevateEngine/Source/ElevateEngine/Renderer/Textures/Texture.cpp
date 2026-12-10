module;

#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include <filesystem>
#include <glm/common.hpp>

#include <glm/glm.hpp>

#include <stb/stb_image.h>

module Elevate.Renderer.Texture;

import Elevate.Foundations.Assert;

namespace Elevate
{
	bool Texture::MatchesPath(std::string pathToMatch)
	{
		std::filesystem::path currentPath = std::filesystem::absolute(m_meta.Path).lexically_normal();
		std::filesystem::path otherPath = std::filesystem::absolute(pathToMatch).lexically_normal();
		return currentPath == otherPath;
	}

	std::shared_ptr<Texture> Texture::CreateFromFile(const std::string& path, TextureType usage)
	{
		return TextureManager::LoadTextureAsync(path, usage);
	}

	std::shared_ptr<Texture> Texture::CreateFromFile(const std::string& path, const TextureMetadata& metadata)
	{
		return TextureManager::LoadTextureAsync(path, metadata);
	}

	std::shared_ptr<Texture> Texture::CreateFromColor(const glm::vec3& color, const std::string& name, uint32_t width, uint32_t height)
	{
		size_t size = 3 * width * height;
		std::vector<unsigned char> pixels(size);

		unsigned char r = static_cast<unsigned char>(color.r);
		unsigned char g = static_cast<unsigned char>(color.g);
		unsigned char b = static_cast<unsigned char>(color.b);

		for (int i = 0; i < size; i += 3)
		{
			pixels[i + 0] = r;
			pixels[i + 1] = g;
			pixels[i + 2] = b;
		}

		TextureMetadata meta = TextureMetadataBuilder()
								   .Name(name)
								   .Path("")
								   .size(width, height)
								   .Format(TextureFormat::RGB)
								   .Usage(TextureType::Diffuse)
								   .Source(TextureSource::Generated)
								   .State(TextureState::Loaded)
								   .Build();

		return CreateFromData(reinterpret_cast<const std::byte*>(pixels.data()), meta);
	}

	std::shared_ptr<Texture> Texture::CreateFromColor(const glm::vec4& color, const std::string& name, uint32_t width, uint32_t height)
	{
		size_t size = 4 * width * height;
		std::vector<unsigned char> pixels(size);

		unsigned char r = static_cast<unsigned char>(glm::clamp(color.r, 0.0f, 1.0f) * 255.0f);
		unsigned char g = static_cast<unsigned char>(glm::clamp(color.g, 0.0f, 1.0f) * 255.0f);
		unsigned char b = static_cast<unsigned char>(glm::clamp(color.b, 0.0f, 1.0f) * 255.0f);
		unsigned char a = static_cast<unsigned char>(glm::clamp(color.a, 0.0f, 1.0f) * 255.0f);

		for (int i = 0; i < size; i += 4)
		{
			pixels[i + 0] = r;
			pixels[i + 1] = g;
			pixels[i + 2] = b;
			pixels[i + 3] = a;
		}

		TextureMetadata meta = TextureMetadataBuilder()
								   .Name(name)
								   .Path("")
								   .size(width, height)
								   .Format(TextureFormat::RGBA)
								   .Usage(TextureType::Diffuse)
								   .Source(TextureSource::Generated)
								   .State(TextureState::Loaded)
								   .Build();

		return CreateFromData(reinterpret_cast<const std::byte*>(pixels.data()), meta);
	}

	std::shared_ptr<Texture> Texture::CreateFromEncodedData(const std::byte* data, size_t size, TextureType usage, const std::string& name)
	{
		if (data == nullptr || size == 0)
		{
			return nullptr;
		}

		int width = 0;
		int height = 0;
		int channels = 0;
		stbi_uc* pixels = stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(data), static_cast<int>(size), &width, &height, &channels, 0);

		if (pixels == nullptr || width <= 0 || height <= 0)
		{
			return nullptr;
		}

		TextureFormat format = TextureFormat::RGBA;
		if (channels == 1 || channels == 2)
		{
			format = TextureFormat::GRAYSCALE;
		}
		else if (channels == 3)
		{
			format = TextureFormat::RGB;
		}

		TextureMetadata meta = TextureMetadataBuilder()
								   .Name(name)
								   .Path("")
								   .size(static_cast<uint32_t>(width), static_cast<uint32_t>(height))
								   .Format(format)
								   .Usage(usage)
								   .Source(TextureSource::Generated)
								   .State(TextureState::Loaded)
								   .Build();

		std::shared_ptr<Texture> texture = CreateFromData(reinterpret_cast<const std::byte*>(pixels), meta);
		stbi_image_free(pixels);
		return texture;
	}
}
