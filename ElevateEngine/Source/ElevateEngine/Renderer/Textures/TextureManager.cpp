module;

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <mutex>
#include <memory>
#include <vector>
#include <filesystem>
#include <string>
#include <tuple>
#include <utility>

#include <stb/stb_image.h>

#include "SVGRasterizer.h"

#ifdef EE_PLATFORM_WEB
#define STB_IMAGE_RESIZE_STATIC
#define STB_IMAGE_RESIZE_IMPLEMENTATION
// Jolt needs Emscripten's SSE emulation flags, which also define __SSE2__ and
// make stb_image_resize2 choose its x86 path. Hide that macro for this header
// so the native WASM SIMD path is used instead of the scalar fallback.
#ifdef __SSE2__
#undef __SSE2__
#endif
#define STBIR_WASM
#include "../../../../Vendor/ImGuiFileDialog/stb/stb_image_resize2.h"
#endif

module Elevate.Renderer.Texture;

import Elevate.Foundations.Paths;
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Services;
import Elevate.Foundations.Tasks;

namespace Elevate
{
	namespace
	{
		bool IsSvgPath(const std::filesystem::path& path)
		{
			std::string extension = path.extension().string();
			std::transform(
				extension.begin(), extension.end(), extension.begin(), [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
			return extension == ".svg";
		}

		std::string MakeTextureCacheKey(const std::string& absPath, const TextureMetadata& meta)
		{
			if ((meta.Width > 0 || meta.Height > 0) && IsSvgPath(absPath))
			{
				return absPath + "#" + std::to_string(meta.Width) + "x" + std::to_string(meta.Height);
			}
			return absPath;
		}
	}

	TextureManager::TextureManager()
	{
		m_defaultTexture = Texture::CreateFromColor({1.0, 1.0, 1.0, 1.0}, "default");

		CoreLogger::Info("Texture Manager Initialized.");
	}

	TextureManager::~TextureManager()
	{
	}

	void TextureManager::LoadTextureTask(TextureMetadata meta)
	{
		int width = 0;
		int height = 0;
		int channels = 0;

		unsigned char* data = nullptr;

		if (IsSvgPath(meta.Path))
		{
			// 0 lets the rasterizer use the SVG's native size, clamped to a
			// minimum so 24px-grid icon SVGs stay crisp at editor icon sizes.
			const int requestedSize = static_cast<int>(std::max(meta.Width, meta.Height));

			RasterizedImage rasterized;
			if (RasterizeSVG(meta.Path.c_str(), requestedSize, rasterized))
			{
				data = rasterized.Pixels;
				width = rasterized.Width;
				height = rasterized.Height;
				channels = rasterized.Channels;
			}
			else
			{
				CoreLogger::Warn("Failed to rasterize SVG texture: {}", meta.Path);
			}
		}
		else
		{
			data = stbi_load(meta.Path.c_str(), &width, &height, &channels, 0);
		}

#ifdef EE_PLATFORM_WEB
		// Large source textures make glGenerateMipmap the dominant upload cost on Web.
		// Downscale on the worker thread before the texture reaches the render thread.
		constexpr int maxTextureDimension = 1024;
		if (data && (width > maxTextureDimension || height > maxTextureDimension))
		{
			const float scale = static_cast<float>(maxTextureDimension) / static_cast<float>(std::max(width, height));
			const int resizedWidth = std::max(1, static_cast<int>(static_cast<float>(width) * scale));
			const int resizedHeight = std::max(1, static_cast<int>(static_cast<float>(height) * scale));

			stbir_pixel_layout layout = STBIR_RGBA;
			if (channels == 1)
			{
				layout = STBIR_1CHANNEL;
			}
			else if (channels == 3)
			{
				layout = STBIR_RGB;
			}

			unsigned char* resized = stbir_resize_uint8_linear(data, width, height, 0, nullptr, resizedWidth, resizedHeight, 0, layout);

			if (resized)
			{
				stbi_image_free(data);
				data = resized;
				width = resizedWidth;
				height = resizedHeight;
				CoreLogger::Info("Downscaled Web texture to {}x{} for faster upload.", width, height);
			}
			else
			{
				CoreLogger::Warn("Failed to downscale Web texture; uploading original {}x{}.", width, height);
			}
		}
#endif

		TextureFormat format = TextureFormat::RGBA;

		switch (channels)
		{
		case 1:
			format = TextureFormat::GRAYSCALE;
			break;
		case 3:
			format = TextureFormat::RGB;
			break;
		case 4:
			format = TextureFormat::RGBA;
			break;
		}

		TextureLoadResult result;
		result.cacheKey = MakeTextureCacheKey(meta.Path, meta);
		result.meta = TextureMetadataBuilder(meta).size(width, height).Format(format).State(data ? TextureState::Loaded : TextureState::Failed).Build();

		result.data = data;
		TextureManager& manager = instance();

		{
			std::lock_guard lock(manager.m_textureMutex);
			manager.m_loadingTextures.push_back(std::move(result));
		}
	}

	std::shared_ptr<Texture> TextureManager::RegisterTexture(std::shared_ptr<Texture> texture)
	{
		if (texture->GetMetadata().Source != TextureSource::File)
		{
			return texture;
		}

		TextureManager& manager = instance();
		std::lock_guard lock(manager.m_textureMutex);

		const std::string cacheKey = MakeTextureCacheKey(texture->GetPath(), texture->GetMetadata());
		auto result = manager.m_Textures.try_emplace(cacheKey, texture);
		return result.first->second;
	}

	std::shared_ptr<Texture> TextureManager::GetTexture(const std::string& path)
	{
		TextureManager& manager = instance();
		std::lock_guard lock(manager.m_textureMutex);

		std::filesystem::path fsPath = std::filesystem::absolute(path);
		auto it = manager.m_Textures.find(fsPath.string());

		return it != manager.m_Textures.end() ? it->second : nullptr;
	}

	std::shared_ptr<Texture> TextureManager::LoadTextureAsync(const std::string& path, TextureType usage)
	{
		TextureMetadata meta = TextureMetadataBuilder().Name(std::filesystem::path(path).filename().string()).Usage(usage).Source(TextureSource::File).Build();

		return LoadTextureAsyncInternal(path, std::move(meta));
	}

	std::shared_ptr<Texture> TextureManager::LoadTextureAsync(const std::string& path, const TextureMetadata& metadata)
	{
		return LoadTextureAsyncInternal(path, TextureMetadata(metadata));
	}

	std::shared_ptr<Texture> TextureManager::LoadTextureAsyncInternal(const std::string& path, TextureMetadata meta)
	{
		auto resolvedPath = PathResolver::Resolve(path);
		std::filesystem::path fsPath = std::filesystem::absolute(resolvedPath);
		std::string absPath = fsPath.string();

		meta.Name = fsPath.filename().string();
		meta.Path = absPath;
		meta.State = TextureState::Unloaded;

		const std::string cacheKey = MakeTextureCacheKey(absPath, meta);
		TextureManager& manager = instance();

		{
			std::lock_guard lock(manager.m_textureMutex);

			auto it = manager.m_Textures.find(cacheKey);
			if (it != manager.m_Textures.end())
			{
				return it->second;
			}
		}

		auto texture = Texture::CreateFromData(nullptr, meta);

		if (!s_scheduler)
		{
			return nullptr;
		}

		s_scheduler->Submit(TaskDescriptor(TaskAffinity::Any, TaskPriority::Normal, "LoadTexture" + path),
			[meta = std::move(meta)]() mutable { instance().LoadTextureTask(std::move(meta)); });

		return texture;
	}

	void TextureManager::UpdateLoadingTextures()
	{
		std::vector<TextureLoadResult> results;
		TextureManager& manager = instance();

		{
			std::lock_guard lock(manager.m_textureMutex);
			results.swap(manager.m_loadingTextures);
		}

		for (auto& result : results)
		{
			std::shared_ptr<Texture> texture;

			{
				std::lock_guard lock(manager.m_textureMutex);

				auto it = manager.m_Textures.find(result.cacheKey);
				if (it != manager.m_Textures.end())
				{
					texture = it->second;
				}
			}

			if (texture)
			{
				if (result.meta.State == TextureState::Loaded)
				{
					CoreLogger::Info("Loaded texture : {}, {}x{}", result.meta.Path, result.meta.Width, result.meta.Height);
				}
				else
				{
					CoreLogger::Error("Failed to load texture : {}", result.meta.Path);
				}

				texture->SetData(result.data, result.meta);
			}

			if (result.data)
			{
				// stb_image and nanosvg both return malloc-allocated pixel buffers.
				std::free(result.data);
			}
		}
	}
}