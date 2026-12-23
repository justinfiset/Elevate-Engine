module;

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

module Elevate.Renderer.Debug.DebugRenderer;

#ifdef EE_EDITOR_BUILD

// Core
import Elevate.Core.Application;
// Renderer
import Elevate.Renderer.Renderer;
import Elevate.Renderer.Buffers;
import Elevate.Renderer.Shaders;
import Elevate.Renderer.RenderState;
import Elevate.Renderer.RendererAPI;

void Elevate::DebugRenderer::Init()
{
	Get().InternalInit();
}

void Elevate::DebugRenderer::Shutdown()
{
	Get().InternalShutdown();
}

void Elevate::DebugRenderer::Render()
{
	if (Application::GetGameState() == GameContextState::EditorMode)
	{
		Get().InternalRender();
	}
	else
	{
		Get().ClearDebugLines();
	}
}

void Elevate::DebugRenderer::AddDebugCone(
	const glm::vec3& origin, const glm::vec3& direction, float radius, float range, uint16_t segmentCount, const glm::vec4& color)
{
	constexpr float TWO_PI = glm::two_pi<float>();

	glm::vec3 forward = glm::normalize(direction);
	glm::vec3 reference = (std::abs(forward.y) < 0.999f) ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
	glm::vec3 center = origin + direction * range;
	glm::vec3 right = glm::normalize(glm::cross(forward, reference));
	glm::vec3 up = glm::normalize(glm::cross(right, forward));

	for (int i = 0; i < segmentCount; i++)
	{
		float angle0 = TWO_PI * static_cast<float>(i) / segmentCount;
		float angle1 = TWO_PI * static_cast<float>(i + 1) / segmentCount;

		glm::vec3 p0 = center + (right * std::cos(angle0) + up * std::sin(angle0)) * radius;
		glm::vec3 p1 = center + (right * std::cos(angle1) + up * std::sin(angle1)) * radius;

		AppendDebugLine({p0, p1, color});
		AppendDebugLine({p0, origin, color});
	}

	UploadDebugLines();
}

void Elevate::DebugRenderer::AddDebugCube(const glm::vec3& origin, const glm::vec3& extent, const glm::vec4& color, glm::vec3 up, const glm::vec3& left)
{
	glm::vec3 right = glm::normalize(-left);
	glm::vec3 normalizedUp = glm::normalize(up);
	glm::vec3 forward = glm::normalize(glm::cross(right, normalizedUp));

	const glm::vec3 x = right * extent.x;
	const glm::vec3 y = normalizedUp * extent.y;
	const glm::vec3 z = forward * extent.z;

	glm::vec3 corners[8] = {origin - x - y - z, origin + x - y - z, origin + x + y - z, origin - x + y - z, origin - x - y + z, origin + x - y + z,
		origin + x + y + z, origin - x + y + z};

	// Bottom
	AppendDebugLine({corners[0], corners[1], color});
	AppendDebugLine({corners[1], corners[5], color});
	AppendDebugLine({corners[5], corners[4], color});
	AppendDebugLine({corners[4], corners[0], color});

	// Top
	AppendDebugLine({corners[3], corners[2], color});
	AppendDebugLine({corners[2], corners[6], color});
	AppendDebugLine({corners[6], corners[7], color});
	AppendDebugLine({corners[7], corners[3], color});

	// Vertical
	AppendDebugLine({corners[0], corners[3], color});
	AppendDebugLine({corners[1], corners[2], color});
	AppendDebugLine({corners[5], corners[6], color});
	AppendDebugLine({corners[4], corners[7], color});

	UploadDebugLines();
}

void Elevate::DebugRenderer::AddDebugSphere(const glm::vec3& center, float radius, const glm::vec4& color, uint16_t segments, uint16_t rings)
{
	if (radius <= 0.0f)
	{
		return;
	}

	if (segments < 3)
		segments = 3;
	if (rings < 3)
		rings = 3;

	const float pi = glm::pi<float>();

	auto pointAt = [&](float latitude, float longitude)
	{
		const float radial = radius * cosf(latitude);
		return center + glm::vec3(radial * cosf(longitude), radius * sinf(latitude), radial * sinf(longitude));
	};

	// Latitude rings.
	for (uint16_t ring = 1; ring < rings; ++ring)
	{
		const float latitude = -pi * 0.5f + pi * ring / rings;

		for (uint16_t segment = 0; segment < segments; ++segment)
		{
			const float longitude0 = glm::two_pi<float>() * segment / segments;
			const float longitude1 = glm::two_pi<float>() * (segment + 1) / segments;

			AppendDebugLine({pointAt(latitude, longitude0), pointAt(latitude, longitude1), color});
		}
	}

	// Longitude meridians.
	const uint16_t meridianCount = segments < 8 ? 4 : static_cast<uint16_t>(segments / 2);
	for (uint16_t meridian = 0; meridian < meridianCount; ++meridian)
	{
		const float longitude = glm::two_pi<float>() * meridian / meridianCount;

		for (uint16_t ring = 0; ring < rings; ++ring)
		{
			const float latitude0 = -pi * 0.5f + pi * ring / rings;
			const float latitude1 = -pi * 0.5f + pi * (ring + 1) / rings;

			AppendDebugLine({pointAt(latitude0, longitude), pointAt(latitude1, longitude), color});
		}
	}

	UploadDebugLines();
}

void Elevate::DebugRenderer::AddDebugCapsule(
	const glm::vec3& center, float radius, float halfHeight, const glm::vec4& color, glm::vec3 up, uint16_t segments, uint16_t capRings)
{
	if (radius <= 0.0f)
	{
		return;
	}

	if (halfHeight < 0.0f)
		halfHeight = 0.0f;
	if (segments < 3)
		segments = 3;
	if (capRings < 2)
		capRings = 2;

	const float axisLength = glm::length(up);
	const glm::vec3 axis = axisLength > 0.0001f ? up / axisLength : glm::vec3(0.0f, 1.0f, 0.0f);
	const glm::vec3 reference = std::abs(axis.y) < 0.999f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
	const glm::vec3 right = glm::normalize(glm::cross(axis, reference));
	const glm::vec3 forward = glm::normalize(glm::cross(right, axis));

	struct CapsuleRing
	{
		float height;
		float radius;
	};

	std::vector<CapsuleRing> rings;
	rings.push_back({-halfHeight - radius, 0.0f});

	const float halfPi = glm::half_pi<float>();
	for (uint16_t ring = 1; ring <= capRings; ++ring)
	{
		const float angle = -halfPi + halfPi * ring / capRings;
		rings.push_back({-halfHeight + radius * sinf(angle), radius * cosf(angle)});
	}

	for (uint16_t ring = 1; ring <= capRings; ++ring)
	{
		const float angle = halfPi * ring / capRings;
		rings.push_back({halfHeight + radius * sinf(angle), radius * cosf(angle)});
	}

	auto pointAt = [&](const CapsuleRing& ring, float longitude)
	{ return center + axis * ring.height + right * (ring.radius * cosf(longitude)) + forward * (ring.radius * sinf(longitude)); };

	for (const CapsuleRing& ring : rings)
	{
		if (ring.radius <= 0.0001f)
		{
			continue;
		}

		for (uint16_t segment = 0; segment < segments; ++segment)
		{
			const float longitude0 = glm::two_pi<float>() * segment / segments;
			const float longitude1 = glm::two_pi<float>() * (segment + 1) / segments;

			AppendDebugLine({pointAt(ring, longitude0), pointAt(ring, longitude1), color});
		}
	}

	const uint16_t meridianCount = segments < 8 ? 4 : static_cast<uint16_t>(segments / 2);
	for (uint16_t meridian = 0; meridian < meridianCount; ++meridian)
	{
		const float longitude = glm::two_pi<float>() * meridian / meridianCount;

		for (std::size_t ring = 0; ring + 1 < rings.size(); ++ring)
		{
			AppendDebugLine({pointAt(rings[ring], longitude), pointAt(rings[ring + 1], longitude), color});
		}
	}

	UploadDebugLines();
}

void Elevate::DebugRenderer::InternalInit()
{
	InitLineRender();
}

void Elevate::DebugRenderer::InternalShutdown()
{
	m_debugLineArray.clear();
	m_lineArray.reset();
	m_lineBuffer.reset();
	m_lineShader.reset();
}

void Elevate::DebugRenderer::InternalRender()
{
	if (m_debugLineArray.empty())
	{
		return;
	}

	// Debug geometry is an editor overlay. Render it through scene meshes so
	// collider outlines remain visible when the collider is inside or behind
	// an opaque object.
	UploadDebugLines();

	RenderState state;
	state.BlendMode = BlendModeType::None;
	state.CullMode = CullFace::None;
	state.DepthTest = false;
	state.DepthWrite = false;
	state.DepthFunc = DepthFunction::Always;
	Renderer::PushRenderState(state);
	// Render the lines
	Renderer::ApplySystemUniforms(m_lineShader);
	Renderer::DrawArray(m_lineArray, DrawPrimitiveType::Lines);
	ClearDebugLines();
}

void Elevate::DebugRenderer::InitLineRender()
{
	m_lineShader = ShaderManager::LoadShader("Debug", "editor://Shaders/debug.vert", "editor://Shaders/debug.frag");

	m_lineBuffer.reset(
		VertexBuffer::Create(reinterpret_cast<const std::byte*>(m_debugLineArray.data()), (uint32_t)m_debugLineArray.size() * sizeof(DebugVertex)));
	m_lineBuffer->SetLayout({
		{ShaderDataType::Float3, "a_Position"},
		{ShaderDataType::Float4, "a_Color"},
	});

	m_lineArray.reset(VertexArray::Create());
	m_lineArray->AddVertexBuffer(m_lineBuffer);
	m_lineArray->Unbind();
}

void Elevate::DebugRenderer::ClearDebugLines()
{
	if (m_debugLineArray.size() > 0)
	{
		m_debugLineArray.clear();

		if (m_lineBuffer)
		{
			m_lineBuffer->Resize(0);
		}
	}
}

void Elevate::DebugRenderer::AddDebugLine(DebugLineData line)
{
	AppendDebugLine(line);
}

void Elevate::DebugRenderer::AppendDebugLine(const DebugLineData& line)
{
	DebugRenderer& instance = Get();
	instance.m_debugLineArray.push_back({line.Start, line.Color});
	instance.m_debugLineArray.push_back({line.End, line.Color});
}

void Elevate::DebugRenderer::UploadDebugLines()
{
	DebugRenderer& instance = Get();

	if (instance.m_lineBuffer)
	{
		instance.m_lineBuffer->SetData(instance.m_debugLineArray.data(), (uint32_t)instance.m_debugLineArray.size() * sizeof(DebugVertex));
	}
}

#endif
