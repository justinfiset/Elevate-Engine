module;

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#ifndef EE_PLATFORM_WEB
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <GLFW/deps/stb_image_write.h>
#endif

module Elevate.Editor.Renderer.Thumbnail.ProjectThumbnailCapture;

#ifdef EE_EDITOR_BUILD

import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Paths;
import Elevate.Foundations.Services;
import Elevate.Foundations.Tasks;
import Elevate.Core.Application;
import Elevate.Renderer.Framebuffers;
import Elevate.Renderer.Renderer;
import Elevate.Renderer.Texture;

namespace Elevate
{
	namespace
	{
		constexpr std::uint32_t k_thumbnailSize = 512;
		constexpr float k_periodicIntervalSeconds = 15.0f;
		constexpr float k_initialDelaySeconds = 2.0f;
		constexpr std::uint32_t k_minRenderedFrames = 2;

		constexpr std::string_view k_userSettingsFolder = "UserSettings";
		constexpr std::string_view k_thumbnailFileName = "Thumbnail.png";

#ifndef EE_PLATFORM_WEB
		std::unique_ptr<Framebuffer> s_targetFramebuffer;
		std::uint32_t s_renderedFrames = 0;
		bool s_readbackInFlight = false;
		bool s_captureRequested = false;
		bool s_hasCapturedOnce = false;
		bool s_capturedForExit = false;

		std::atomic<bool> s_writeInFlight = false;
		TaskHandle s_writeTaskHandle{};
		bool s_hasWriteTaskHandle = false;

		bool s_initialized = false;
		std::chrono::steady_clock::time_point s_initTime{};
		std::chrono::steady_clock::time_point s_lastCaptureTime{};

		void EnsureInitialized()
		{
			if (!s_initialized)
			{
				s_initTime = std::chrono::steady_clock::now();
				s_lastCaptureTime = s_initTime;
				s_initialized = true;
			}
		}

		bool EnsureTargetFramebuffer()
		{
			if (!s_targetFramebuffer)
			{
				s_targetFramebuffer.reset(Framebuffer::Create(k_thumbnailSize, k_thumbnailSize, {TextureFormat::RGBA}, false));
			}
			return s_targetFramebuffer != nullptr;
		}

		bool BlitCenterSquareFromMain()
		{
			Framebuffer& source = Renderer::GetMainFramebuffer();
			const std::uint32_t srcW = source.GetWidth();
			const std::uint32_t srcH = source.GetHeight();
			if (srcW == 0 || srcH == 0)
			{
				return false;
			}

			if (!EnsureTargetFramebuffer())
			{
				return false;
			}

			const std::uint32_t cropSize = std::min(srcW, srcH);
			const std::uint32_t srcX = (srcW - cropSize) / 2;
			const std::uint32_t srcY = (srcH - cropSize) / 2;

			source.BlitColorRegionTo(*s_targetFramebuffer, srcX, srcY, cropSize, cropSize);
			return true;
		}

		bool WriteRgbaPixelsAsPng(
			const std::vector<std::uint8_t>& rgbaPixels, std::uint32_t width, std::uint32_t height, const std::filesystem::path& outputPath)
		{
			if (width == 0 || height == 0 || rgbaPixels.size() < static_cast<size_t>(width) * height * 4)
			{
				return false;
			}

			// Flip vertically (OpenGL framebuffer origin is bottom-left) and strip alpha so the
			// generated thumbnail is always opaque and compact.
			std::vector<std::uint8_t> rgbPixels(static_cast<size_t>(width) * height * 3);
			for (std::uint32_t y = 0; y < height; ++y)
			{
				const std::uint32_t srcY = height - 1 - y;
				const std::uint8_t* srcRow = rgbaPixels.data() + static_cast<size_t>(srcY) * width * 4;
				std::uint8_t* dstRow = rgbPixels.data() + static_cast<size_t>(y) * width * 3;
				for (std::uint32_t x = 0; x < width; ++x)
				{
					dstRow[x * 3 + 0] = srcRow[x * 4 + 0];
					dstRow[x * 3 + 1] = srcRow[x * 4 + 1];
					dstRow[x * 3 + 2] = srcRow[x * 4 + 2];
				}
			}

			std::error_code ec;
			std::filesystem::create_directories(outputPath.parent_path(), ec);
			if (ec)
			{
				CoreLogger::Warn("ProjectThumbnailCapture: failed to create directory '{}': {}", outputPath.parent_path().string(), ec.message());
				return false;
			}

			std::filesystem::path tempPath = outputPath;
			tempPath += ".tmp";

			const int written =
				stbi_write_png(tempPath.string().c_str(), static_cast<int>(width), static_cast<int>(height), 3, rgbPixels.data(), static_cast<int>(width * 3));
			if (written == 0)
			{
				std::filesystem::remove(tempPath, ec);
				CoreLogger::Warn("ProjectThumbnailCapture: failed to write PNG '{}'.", tempPath.string());
				return false;
			}

			std::filesystem::rename(tempPath, outputPath, ec);
			if (ec)
			{
				std::error_code removeEc;
				std::filesystem::remove(outputPath, removeEc);
				ec.clear();
				std::filesystem::rename(tempPath, outputPath, ec);
				if (ec)
				{
					std::filesystem::remove(tempPath, removeEc);
					CoreLogger::Warn("ProjectThumbnailCapture: failed to finalize thumbnail '{}': {}", outputPath.string(), ec.message());
					return false;
				}
			}

			return true;
		}

		void WaitForPendingWrite()
		{
			if (s_hasWriteTaskHandle)
			{
				if (auto scheduler = Application::Get().GetServices().Resolve<ITaskScheduler>())
				{
					scheduler->Wait(s_writeTaskHandle);
				}
				s_hasWriteTaskHandle = false;
			}
		}

		void SubmitAsyncWrite(std::vector<std::uint8_t> pixels, std::uint32_t width, std::uint32_t height)
		{
			std::filesystem::path outputPath = ProjectThumbnailCapture::GetThumbnailPath();
			auto scheduler = Application::Get().GetServices().Resolve<ITaskScheduler>();
			if (!scheduler)
			{
				WriteRgbaPixelsAsPng(pixels, width, height, outputPath);
				return;
			}

			s_writeInFlight.store(true, std::memory_order_release);
			s_writeTaskHandle = scheduler->Submit(TaskDescriptor(TaskAffinity::IOThread, TaskPriority::Low, "WriteProjectThumbnail"),
				[pixels = std::move(pixels), width, height, outputPath = std::move(outputPath)]()
				{
					struct WriteFlagGuard
					{
						~WriteFlagGuard()
						{
							s_writeInFlight.store(false, std::memory_order_release);
						}
					} guard;

					WriteRgbaPixelsAsPng(pixels, width, height, outputPath);
				});
			s_hasWriteTaskHandle = true;
		}

		bool TryBeginAsyncCapture()
		{
			if (s_readbackInFlight || s_writeInFlight.load(std::memory_order_acquire))
			{
				return false;
			}

			if (!BlitCenterSquareFromMain())
			{
				return false;
			}

			if (!s_targetFramebuffer->BeginAsyncReadColorPixelsRGBA())
			{
				return false;
			}

			s_readbackInFlight = true;
			s_captureRequested = false;
			s_hasCapturedOnce = true;
			s_lastCaptureTime = std::chrono::steady_clock::now();
			return true;
		}

		void PollAsyncReadback()
		{
			if (!s_readbackInFlight || !s_targetFramebuffer)
			{
				return;
			}

			std::vector<std::uint8_t> pixels;
			if (!s_targetFramebuffer->FinishAsyncReadColorPixelsRGBA(pixels, false))
			{
				return;
			}

			s_readbackInFlight = false;
			SubmitAsyncWrite(std::move(pixels), s_targetFramebuffer->GetWidth(), s_targetFramebuffer->GetHeight());
		}
#endif // !EE_PLATFORM_WEB
	}

	std::filesystem::path ProjectThumbnailCapture::GetThumbnailPath()
	{
		return Paths::Content().root_directory() / std::string(k_userSettingsFolder) / std::string(k_thumbnailFileName);
	}

	void ProjectThumbnailCapture::Update()
	{
#ifndef EE_PLATFORM_WEB
		EnsureInitialized();
		s_capturedForExit = false;

		if (Application::GetGameState() == GameContextState::EditorMode)
		{
			const Framebuffer& mainFb = Renderer::GetMainFramebuffer();
			if (mainFb.GetWidth() > 0 && mainFb.GetHeight() > 0)
			{
				++s_renderedFrames;
			}
		}

		PollAsyncReadback();

		if (Application::GetGameState() != GameContextState::EditorMode || s_renderedFrames < k_minRenderedFrames)
		{
			return;
		}

		if (s_readbackInFlight || s_writeInFlight.load(std::memory_order_acquire))
		{
			return;
		}

		const auto now = std::chrono::steady_clock::now();
		const float elapsedSinceInit = std::chrono::duration<float>(now - s_initTime).count();
		const float elapsedSinceLastCapture = std::chrono::duration<float>(now - s_lastCaptureTime).count();

		const bool initialReady = !s_hasCapturedOnce && (TextureManager::IsAllLoaded() || elapsedSinceInit >= k_initialDelaySeconds);
		const bool periodicReady = s_hasCapturedOnce && elapsedSinceLastCapture >= k_periodicIntervalSeconds;

		if (s_captureRequested || initialReady || periodicReady)
		{
			TryBeginAsyncCapture();
		}
#endif
	}

	void ProjectThumbnailCapture::Capture()
	{
#ifndef EE_PLATFORM_WEB
		EnsureInitialized();

		if (Application::GetGameState() != GameContextState::EditorMode || s_renderedFrames < k_minRenderedFrames)
		{
			s_captureRequested = true;
			return;
		}

		if (!TryBeginAsyncCapture())
		{
			s_captureRequested = true;
		}
#endif
	}

	void ProjectThumbnailCapture::RequestCapture()
	{
#ifndef EE_PLATFORM_WEB
		s_captureRequested = true;
#endif
	}

	void ProjectThumbnailCapture::CaptureNow()
	{
#ifndef EE_PLATFORM_WEB
		EnsureInitialized();

		if (s_capturedForExit)
		{
			return;
		}
		s_capturedForExit = true;

		if (s_readbackInFlight && s_targetFramebuffer)
		{
			s_targetFramebuffer->CancelAsyncReadColorPixels();
			s_readbackInFlight = false;
		}

		WaitForPendingWrite();

		if (Application::GetGameState() != GameContextState::EditorMode || s_renderedFrames == 0)
		{
			return;
		}

		if (!BlitCenterSquareFromMain())
		{
			return;
		}

		std::vector<std::uint8_t> pixels;
		if (!s_targetFramebuffer->ReadColorPixelsRGBA(pixels))
		{
			return;
		}

		if (WriteRgbaPixelsAsPng(pixels, s_targetFramebuffer->GetWidth(), s_targetFramebuffer->GetHeight(), GetThumbnailPath()))
		{
			s_hasCapturedOnce = true;
			s_captureRequested = false;
			s_lastCaptureTime = std::chrono::steady_clock::now();
		}
#endif
	}

	void ProjectThumbnailCapture::Shutdown()
	{
#ifndef EE_PLATFORM_WEB
		if (s_readbackInFlight && s_targetFramebuffer)
		{
			s_targetFramebuffer->CancelAsyncReadColorPixels();
			s_readbackInFlight = false;
		}

		WaitForPendingWrite();

		s_targetFramebuffer.reset();
		s_renderedFrames = 0;
		s_captureRequested = false;
		s_hasCapturedOnce = false;
		s_capturedForExit = false;
		s_initialized = false;
#endif
	}
}

#endif // EE_EDITOR_BUILD
