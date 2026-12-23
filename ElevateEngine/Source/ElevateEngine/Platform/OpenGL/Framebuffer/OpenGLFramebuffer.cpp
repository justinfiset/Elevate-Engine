
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "OpenGLFramebuffer.h"

#include <ElevateEngine/Platform/OpenGL/GLDebug.h>
#include <ElevateEngine/Platform/OpenGL/GraphicsAPI.h>
#include <GLFW/glfw3.h>

import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Assert;
import Elevate.Renderer.GraphicsContext;

namespace Elevate
{
	constexpr GLenum ToOpenGL(TextureFilter filter)
	{
		switch (filter)
		{
		case TextureFilter::Nearest:
			return GL_NEAREST;
		case TextureFilter::Linear:
			return GL_LINEAR;
		default:
			return GL_NEAREST;
		}
	}

	OpenGLFramebuffer::OpenGLFramebuffer(
		const std::vector<std::shared_ptr<Texture>>& colorTextures, std::shared_ptr<Texture> depthTexture, bool depthAsRenderbuffer)
	{
		GLCheck(glGenFramebuffers(1, &m_frameBufferId));
		Bind();

		if (!colorTextures.empty())
		{
			std::vector<GLenum> drawBuffers;

			for (size_t i = 0; i < colorTextures.size(); ++i)
			{
				auto& tex = colorTextures[i];
				Assert::That(tex->GetWidth() > 0 && tex->GetHeight() > 0, "Framebuffer texture dimensions must be positive");

				GLuint texId = static_cast<GLuint>(reinterpret_cast<intptr_t>(tex->GetNativeHandle()));
				GLenum attachmentPoint = GL_COLOR_ATTACHMENT0 + static_cast<GLenum>(i);

				GLCheck(glFramebufferTexture2D(GL_FRAMEBUFFER, attachmentPoint, GL_TEXTURE_2D, texId, 0));

				m_colorAttachments.emplace_back(tex, static_cast<uint32_t>(i));
				drawBuffers.push_back(attachmentPoint);
			}

			GLCheck(glDrawBuffers(static_cast<GLsizei>(drawBuffers.size()), drawBuffers.data()));
		}
		else
		{
#if defined(EE_PLATFORM_WEB)
			GLenum drawBuffers[1] = {GL_NONE};
			GLCheck(glDrawBuffers(1, drawBuffers));
#else
			GLCheck(glDrawBuffer(GL_NONE));
#endif
			GLCheck(glReadBuffer(GL_NONE));
		}

		if (depthTexture)
		{
			GLuint depthId = static_cast<GLuint>(reinterpret_cast<intptr_t>(depthTexture->GetNativeHandle()));
			GLenum attachmentType = (depthTexture->GetMetadata().Format == TextureFormat::DEPTH24_STENCIL8) ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT;

			GLCheck(glFramebufferTexture2D(GL_FRAMEBUFFER, attachmentType, GL_TEXTURE_2D, depthId, 0));
			if (depthTexture->GetMetadata().WrapS == TextureWrap::ClampToBorder)
			{
				GLCheck(glBindTexture(GL_TEXTURE_2D, depthId));
#if defined(EE_PLATFORM_WEB)
				GLCheck(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE));
				GLCheck(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE));
#else
				float borderColor[] = {1.0f, 1.0f, 1.0f, 1.0f};
				GLCheck(glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor));
#endif
				GLCheck(glBindTexture(GL_TEXTURE_2D, 0));
			}

			m_depthAttachment = FramebufferDepthAttachment{depthTexture, false};
		}
		else if (depthAsRenderbuffer)
		{
			uint32_t w = colorTextures.empty() ? 1280 : colorTextures[0]->GetWidth();
			uint32_t h = colorTextures.empty() ? 720 : colorTextures[0]->GetHeight();

			GLCheck(glGenRenderbuffers(1, &m_renderBufferId));
			GLCheck(glBindRenderbuffer(GL_RENDERBUFFER, m_renderBufferId));
			GLCheck(glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h));
			GLCheck(glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_renderBufferId));
			GLCheck(glBindRenderbuffer(GL_RENDERBUFFER, 0));

			m_depthAttachment = FramebufferDepthAttachment{nullptr, true};
		}

		CheckCompleteness();
		Unbind();
	}

	OpenGLFramebuffer::~OpenGLFramebuffer()
	{
		if (GraphicsContext::CanUseContext() && glfwGetCurrentContext() != nullptr)
		{
			CancelAsyncReadColorPixels();
		}

		// todo use this
		// GLCheck(glDeleteFramebuffers(1, &m_frameBufferId));
		// if (m_renderBufferId != 0)
		//{
		//	GLCheck(glDeleteRenderbuffers(1, &m_renderBufferId));
		//}
	}

	void OpenGLFramebuffer::Bind() const
	{
		glBindFramebuffer(GL_FRAMEBUFFER, m_frameBufferId);
	}

	void OpenGLFramebuffer::Unbind() const
	{
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	}

	void OpenGLFramebuffer::BlitFramebufferToScreen(uint32_t screenWidth, uint32_t screenHeight) const
	{
		if (m_colorAttachments.empty())
		{
			CoreLogger::Warn("Cannot blit a framebuffer without color attachments to screen!");
			return;
		}

		GLCheck(glBindFramebuffer(GL_READ_FRAMEBUFFER, m_frameBufferId));
		GLCheck(glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0));

		uint32_t srcW = !m_colorAttachments.empty() ? m_colorAttachments[0].Tex->GetWidth() : 1280;
		uint32_t srcH = !m_colorAttachments.empty() ? m_colorAttachments[0].Tex->GetHeight() : 720;

		bool isMagnifying = (screenWidth >= srcW) && (screenHeight >= srcH);
		auto filterType = isMagnifying ? m_colorAttachments[0].Tex->GetMetadata().MagFilter : m_colorAttachments[0].Tex->GetMetadata().MinFilter;
		GLenum filter = ToOpenGL(filterType);
		if (filter != GL_NEAREST && filter != GL_LINEAR)
		{
			filter = GL_LINEAR;
		}

		GLCheck(glBlitFramebuffer(0, 0, srcW, srcH, 0, 0, screenWidth, screenHeight, GL_COLOR_BUFFER_BIT, filter));

		GLCheck(glBindFramebuffer(GL_FRAMEBUFFER, 0));
	}

	void OpenGLFramebuffer::Rescale(uint32_t width, uint32_t height)
	{
		if (width == m_width && height == m_height)
			return;

		m_width = width;
		m_height = height;

		if (width == 0 || height == 0)
			return;

		Bind();

		for (auto& attachment : m_colorAttachments)
		{
			if (auto& tex = attachment.Tex)
			{
				if (tex->GetWidth() == width && tex->GetHeight() == height)
					continue;

				TextureMetadata meta = tex->GetMetadata();
				meta.Width = width;
				meta.Height = height;
				tex->SetData(nullptr, meta);

				GLuint texId = static_cast<GLuint>(reinterpret_cast<intptr_t>(tex->GetNativeHandle()));
				GLCheck(glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + attachment.Index, GL_TEXTURE_2D, texId, 0));
			}
		}

		if (m_depthAttachment.has_value())
		{
			if (m_depthAttachment->Tex)
			{
				auto& depthTex = m_depthAttachment->Tex;
				TextureMetadata meta = depthTex->GetMetadata();
				meta.Width = width;
				meta.Height = height;
				depthTex->SetData(nullptr, meta);

				GLuint depthId = static_cast<GLuint>(reinterpret_cast<intptr_t>(depthTex->GetNativeHandle()));
				GLenum attachmentType = (meta.Format == TextureFormat::DEPTH24_STENCIL8) ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT;

				GLCheck(glFramebufferTexture2D(GL_FRAMEBUFFER, attachmentType, GL_TEXTURE_2D, depthId, 0));
			}
			else if (m_depthAttachment->IsRenderbuffer && m_renderBufferId != 0)
			{
				GLCheck(glBindRenderbuffer(GL_RENDERBUFFER, m_renderBufferId));
				GLCheck(glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height));
				GLCheck(glBindRenderbuffer(GL_RENDERBUFFER, 0));
			}
		}

		CheckCompleteness();
		Unbind();
	}

	void OpenGLFramebuffer::BlitColorRegionTo(const Framebuffer& target, uint32_t srcX, uint32_t srcY, uint32_t srcWidth, uint32_t srcHeight) const
	{
		if (m_colorAttachments.empty() || srcWidth == 0 || srcHeight == 0 || target.GetWidth() == 0 || target.GetHeight() == 0)
		{
			return;
		}

		const auto& glFB = dynamic_cast<const OpenGLFramebuffer&>(target);
		GLuint targetID = glFB.m_frameBufferId;

		const GLint srcX0 = static_cast<GLint>(std::min(srcX, m_width));
		const GLint srcY0 = static_cast<GLint>(std::min(srcY, m_height));
		const GLint srcX1 = static_cast<GLint>(std::min(srcX + srcWidth, m_width));
		const GLint srcY1 = static_cast<GLint>(std::min(srcY + srcHeight, m_height));

		if (srcX1 <= srcX0 || srcY1 <= srcY0)
		{
			return;
		}

		glBindFramebuffer(GL_READ_FRAMEBUFFER, m_frameBufferId);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, targetID);

		const GLenum drawBuffers[] = {GL_COLOR_ATTACHMENT0};
		glReadBuffer(GL_COLOR_ATTACHMENT0);
		glDrawBuffers(1, drawBuffers);

		glBlitFramebuffer(srcX0, srcY0, srcX1, srcY1, 0, 0, target.GetWidth(), target.GetHeight(), GL_COLOR_BUFFER_BIT, GL_LINEAR);

		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	}

	void OpenGLFramebuffer::BlitDepthTo(const Framebuffer& target) const
	{
		const auto& glFB = dynamic_cast<const OpenGLFramebuffer&>(target);
		GLuint targetID = glFB.m_frameBufferId;

		glBindFramebuffer(GL_READ_FRAMEBUFFER, m_frameBufferId);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, targetID);

		glBlitFramebuffer(0, 0, m_width, m_height, 0, 0, target.GetWidth(), target.GetHeight(), GL_DEPTH_BUFFER_BIT, GL_NEAREST);

		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	}

	bool OpenGLFramebuffer::ReadColorPixelsRGBA(std::vector<uint8_t>& outPixels) const
	{
		if (m_width == 0 || m_height == 0 || m_colorAttachments.empty())
		{
			return false;
		}

		outPixels.resize(static_cast<size_t>(m_width) * m_height * 4);

		GLCheck(glBindFramebuffer(GL_READ_FRAMEBUFFER, m_frameBufferId));
		GLCheck(glReadBuffer(GL_COLOR_ATTACHMENT0));
#ifndef EE_PLATFORM_WEB
		GLCheck(glBindBuffer(GL_PIXEL_PACK_BUFFER, 0));
#endif
		GLCheck(glPixelStorei(GL_PACK_ALIGNMENT, 1));
		GLCheck(glReadPixels(0, 0, static_cast<GLsizei>(m_width), static_cast<GLsizei>(m_height), GL_RGBA, GL_UNSIGNED_BYTE, outPixels.data()));
		GLCheck(glBindFramebuffer(GL_READ_FRAMEBUFFER, 0));

		return true;
	}

	bool OpenGLFramebuffer::BeginAsyncReadColorPixelsRGBA()
	{
#ifdef EE_PLATFORM_WEB
		return false;
#else
		if (m_width == 0 || m_height == 0 || m_colorAttachments.empty() || m_readbackPending)
		{
			return false;
		}

		const size_t byteSize = static_cast<size_t>(m_width) * m_height * 4;
		if (m_readbackPBO == 0)
		{
			GLCheck(glGenBuffers(1, &m_readbackPBO));
		}

		GLCheck(glBindBuffer(GL_PIXEL_PACK_BUFFER, m_readbackPBO));
		if (m_readbackBufferSize != byteSize)
		{
			GLCheck(glBufferData(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(byteSize), nullptr, GL_STREAM_READ));
			m_readbackBufferSize = byteSize;
		}

		GLCheck(glBindFramebuffer(GL_READ_FRAMEBUFFER, m_frameBufferId));
		GLCheck(glReadBuffer(GL_COLOR_ATTACHMENT0));
		GLCheck(glPixelStorei(GL_PACK_ALIGNMENT, 1));
		GLCheck(glReadPixels(0, 0, static_cast<GLsizei>(m_width), static_cast<GLsizei>(m_height), GL_RGBA, GL_UNSIGNED_BYTE, nullptr));
		GLCheck(glBindBuffer(GL_PIXEL_PACK_BUFFER, 0));
		GLCheck(glBindFramebuffer(GL_READ_FRAMEBUFFER, 0));

		m_readbackFence = static_cast<void*>(glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0));
		glFlush();

		m_readbackWidth = m_width;
		m_readbackHeight = m_height;
		m_readbackPending = true;
		return true;
#endif
	}

	bool OpenGLFramebuffer::IsAsyncReadColorPixelsReady() const
	{
#ifdef EE_PLATFORM_WEB
		return false;
#else
		if (!m_readbackPending)
		{
			return false;
		}
		if (!m_readbackFence)
		{
			return true;
		}

		const GLenum status = glClientWaitSync(static_cast<GLsync>(m_readbackFence), 0, 0);
		return status == GL_ALREADY_SIGNALED || status == GL_CONDITION_SATISFIED || status == GL_WAIT_FAILED;
#endif
	}

	bool OpenGLFramebuffer::FinishAsyncReadColorPixelsRGBA(std::vector<uint8_t>& outPixels, bool waitIfPending)
	{
#ifdef EE_PLATFORM_WEB
		(void)outPixels;
		(void)waitIfPending;
		return false;
#else
		if (!m_readbackPending)
		{
			return false;
		}

		if (m_readbackFence)
		{
			GLsync fence = static_cast<GLsync>(m_readbackFence);
			const GLbitfield flags = waitIfPending ? GL_SYNC_FLUSH_COMMANDS_BIT : 0;
			const GLuint64 timeoutNs = waitIfPending ? 1000000000ULL : 0ULL;
			const GLenum status = glClientWaitSync(fence, flags, timeoutNs);

			if (!waitIfPending && status == GL_TIMEOUT_EXPIRED)
			{
				return false;
			}

			glDeleteSync(fence);
			m_readbackFence = nullptr;

			if (status == GL_WAIT_FAILED || (waitIfPending && status == GL_TIMEOUT_EXPIRED))
			{
				m_readbackPending = false;
				return false;
			}
		}

		const size_t byteSize = static_cast<size_t>(m_readbackWidth) * m_readbackHeight * 4;
		outPixels.resize(byteSize);

		GLCheck(glBindBuffer(GL_PIXEL_PACK_BUFFER, m_readbackPBO));
		GLCheck(glGetBufferSubData(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(byteSize), outPixels.data()));
		GLCheck(glBindBuffer(GL_PIXEL_PACK_BUFFER, 0));

		m_readbackPending = false;
		return true;
#endif
	}

	void OpenGLFramebuffer::CancelAsyncReadColorPixels()
	{
#ifndef EE_PLATFORM_WEB
		if (m_readbackFence)
		{
			glDeleteSync(static_cast<GLsync>(m_readbackFence));
			m_readbackFence = nullptr;
		}
		if (m_readbackPBO != 0)
		{
			glDeleteBuffers(1, &m_readbackPBO);
			m_readbackPBO = 0;
		}
		m_readbackBufferSize = 0;
		m_readbackWidth = 0;
		m_readbackHeight = 0;
		m_readbackPending = false;
#endif
	}

	bool OpenGLFramebuffer::CheckCompleteness() const
	{
		uint32_t status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
		if (status != GL_FRAMEBUFFER_COMPLETE)
		{
			const char* msg = GetFramebufferStatusString(status);
			CoreLogger::Error("Framebuffer error: {}", msg);
			return false;
		}
		return true;
	}

	const char* OpenGLFramebuffer::GetFramebufferStatusString(uint32_t status) const
	{
		switch (status)
		{
		case GL_FRAMEBUFFER_COMPLETE:
			return "COMPLETE";
		case GL_FRAMEBUFFER_UNDEFINED:
			return "UNDEFINED";
		case GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT:
			return "INCOMPLETE_ATTACHMENT";
		case GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT:
			return "MISSING_ATTACHMENT";
		case GL_FRAMEBUFFER_UNSUPPORTED:
			return "UNSUPPORTED_FORMAT";
		case GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE:
			return "INCOMPLETE_MULTISAMPLE";
		default:
			return "UNKNOWN_ERROR";
		}
	}
}
