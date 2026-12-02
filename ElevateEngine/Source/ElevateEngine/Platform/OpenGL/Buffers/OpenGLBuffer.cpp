
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <new>

#include "OpenGLBuffer.h"

#include <ElevateEngine/Platform/OpenGL/GraphicsAPI.h>
#include <GLFW/glfw3.h>
#include <ElevateEngine/Platform/OpenGL/GLDebug.h>

import Elevate.Foundations.CoreLogger;
import Elevate.Renderer.Buffers;
import Elevate.Renderer.GraphicsContext;

namespace Elevate
{
	inline void CreateBuffers(int32_t n, uint32_t* ids)
	{
#ifdef EE_SUPPORTS_DSA
		glCreateBuffers(n, ids);
#else
		glGenBuffers(n, ids);
#endif
	}

	inline void NamedBufferData(uint32_t buffer, uint32_t target, size_t size, const void* data, uint32_t usage)
	{
#ifdef EE_SUPPORTS_DSA
		glNamedBufferData(buffer, size, data, usage);
#else
		glBindBuffer(target, buffer);
		glBufferData(target, size, data, usage);
#endif
	}

	///////////////////////////////////////////////////////////////////////////////////////
	// VertexBuffer ///////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////
	OpenGLVertexBuffer::OpenGLVertexBuffer(const void* vertices, uint32_t size)
		: VertexBuffer(vertices, size)
	{
		GLCheck(CreateBuffers(1, &m_rendererID));
		SetData(vertices, size);
	}

	OpenGLVertexBuffer::~OpenGLVertexBuffer()
	{
		// Check if the OpenGl context is still active before performing actions
		if (GraphicsContext::CanUseContext())
		{
			GLCheck(glDeleteBuffers(1, &m_rendererID));
		}
	}

	void OpenGLVertexBuffer::Bind() const
	{
		GLCheck(glBindBuffer(GL_ARRAY_BUFFER, m_rendererID));
	}

	void OpenGLVertexBuffer::Unbind() const
	{
		GLCheck(glBindBuffer(GL_ARRAY_BUFFER, 0));
	}

	void OpenGLVertexBuffer::SetData(const void* newData, uint32_t size)
	{
		if (m_rendererID != 0)
		{
			data = newData;
			SetSize(size);

			if (newData)
			{
				GLCheck(NamedBufferData(m_rendererID, GL_ARRAY_BUFFER, size, data, GL_DYNAMIC_DRAW));
			}
		}
		else
		{
			CoreLogger::Error("ERROR : (OpenGLVertexBuffer::SetData) Buffer is not initialized yet.");
		}
	}

	void OpenGLVertexBuffer::Resize(uint32_t newSize)
	{
		if (m_rendererID == 0)
		{
			CoreLogger::Error("ERROR : (OpenGLVertexBuffer::Resize) Buffer is not initialized yet.");
			return;
		}

		if (newSize > 0 && !data)
		{
			CoreLogger::Error("ERROR : (OpenGLVertexBuffer::Resize) Cannot grow a VertexBuffer without source data.");
			return;
		}

		GLCheck(NamedBufferData(m_rendererID, GL_ARRAY_BUFFER, newSize, newSize > 0 ? data : nullptr, GL_DYNAMIC_DRAW));
		SetSize(newSize);
		if (newSize == 0)
		{
			data = nullptr;
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////
	// IndexBuffer ////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////
	OpenGLIndexBuffer::OpenGLIndexBuffer(const void* indices, uint32_t count)
		: m_count(count)
	{
		GLCheck(CreateBuffers(1, &m_rendererID));
#ifdef EE_SUPPORTS_DSA
		GLCheck(glNamedBufferData(m_rendererID, count * sizeof(uint32_t), indices, GL_STATIC_DRAW));
#else
		// ELEMENT_ARRAY_BUFFER bindings are VAO state. Creating an index buffer must
		// not replace the element binding of whichever VAO happens to be bound,
		// otherwise publishing a mesh can corrupt the fullscreen quad.
		GLCheck(glBindVertexArray(0));
		GLCheck(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_rendererID));
		GLCheck(glBufferData(GL_ELEMENT_ARRAY_BUFFER, count * sizeof(uint32_t), indices, GL_STATIC_DRAW));
		GLCheck(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
#endif
	}

	OpenGLIndexBuffer::~OpenGLIndexBuffer()
	{
		// Check if the OpenGl context is still active before performing actions
		if (GraphicsContext::CanUseContext())
		{
			GLCheck(glDeleteBuffers(1, &m_rendererID));
		}
	}

	void OpenGLIndexBuffer::Bind() const
	{
		GLCheck(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_rendererID));
	}

	void OpenGLIndexBuffer::Unbind() const
	{
		GLCheck(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
	}
}
