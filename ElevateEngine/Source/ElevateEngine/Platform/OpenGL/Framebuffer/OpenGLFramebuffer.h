#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include <memory>

import Elevate.Renderer.Framebuffers;
import Elevate.Renderer.Texture;

namespace Elevate
{
	class OpenGLFramebuffer : public Framebuffer
	{
	public:
		OpenGLFramebuffer(const std::vector<std::shared_ptr<Texture>>& colorTextures, std::shared_ptr<Texture> depthTexture, bool depthAsRenderbuffer);
		~OpenGLFramebuffer();

		void Bind() const override;
		void Unbind() const override;
		void BlitFramebufferToScreen(uint32_t screenWidth, uint32_t screenHeight) const override;
		void Rescale(uint32_t width, uint32_t height) override;

		void BlitColorRegionTo(const Framebuffer& target, uint32_t srcX, uint32_t srcY, uint32_t srcWidth, uint32_t srcHeight) const override;
		void BlitDepthTo(const Framebuffer& target) const override;

		bool ReadColorPixelsRGBA(std::vector<uint8_t>& outPixels) const override;
		bool BeginAsyncReadColorPixelsRGBA() override;
		bool IsAsyncReadColorPixelsReady() const override;
		bool FinishAsyncReadColorPixelsRGBA(std::vector<uint8_t>& outPixels, bool waitIfPending = false) override;
		void CancelAsyncReadColorPixels() override;

		inline uint32_t GetFrameBufferId() const override
		{
			return m_frameBufferId;
		}

	private:
		bool CheckCompleteness() const;
		const char* GetFramebufferStatusString(uint32_t status) const;

	private:
		// IDs
		uint32_t m_frameBufferId = 0;
		uint32_t m_renderBufferId = 0;

		// Async pixel readback state
		uint32_t m_readbackPBO = 0;
		size_t m_readbackBufferSize = 0;
		uint32_t m_readbackWidth = 0;
		uint32_t m_readbackHeight = 0;
		void* m_readbackFence = nullptr;
		bool m_readbackPending = false;
	};
}
