module;

#include <memory>
#include <span>
#include <algorithm>
#include <cmath>
#include <limits>

#include <glm/gtc/matrix_transform.hpp>

module Elevate.Renderer.Scene.Lighting;

import Elevate.Renderer.Lights.Light;
import Elevate.Renderer.Lights.Contract;
import Elevate.Renderer.Camera;
import Elevate.Renderer.Shaders;

namespace Elevate
{
	SceneLighting::ShaderBinder SceneLighting::s_shaderBinder = nullptr;

	void SceneLighting::SetShaderBinder(ShaderBinder binder)
	{
		s_shaderBinder = binder;
	}

	void SceneLighting::UploadToShader(const std::shared_ptr<Shader>& shader) const
	{
		if (shader)
		{
			if (s_shaderBinder)
			{
				s_shaderBinder(shader);
			}

			if (m_dirLight)
			{
				shader->UseDirLight(&m_dirLight->GetLight(), m_dirLight->CalculateDirection());
			}

			size_t pointLightsCount = m_pointLights.size();
			shader->SetUniform1i("u_NumPointLights", (int)pointLightsCount);
			for (size_t i = 0; i < pointLightsCount; i++)
			{
				m_pointLights[i]->UploadToShader(shader.get(), (uint32_t)i);
			}

			size_t spotLightsCount = m_spotLights.size();
			shader->SetUniform1i("u_NumSpotLights", (int)spotLightsCount);
			for (size_t i = 0; i < spotLightsCount; i++)
			{
				m_spotLights[i]->UploadToShader(shader.get(), (uint32_t)i);
			}
		}
	}

	const IDirectionalLight* SceneLighting::GetDirLight() const
	{
		return m_dirLight;
	}

	glm::mat4 SceneLighting::GetDirectionalLightSpaceMatrix(const std::span<const glm::vec3> cameraCorners) const
	{
		if (!m_dirLight)
		{
			return glm::mat4(1.0f);
		}

		glm::mat4 lightWorld = m_dirLight->GetWorldMatrix();

		glm::vec3 center(0.0f);
		for (const auto& corner : cameraCorners)
		{
			center += corner;
		}
		center /= static_cast<float>(cameraCorners.size());

		glm::vec3 lightDir = glm::normalize(glm::vec3(lightWorld[2]));
		glm::vec3 upDir = glm::normalize(glm::vec3(lightWorld[1]));

		if (std::abs(glm::dot(lightDir, upDir)) > 0.99f)
		{
			upDir = glm::normalize(glm::vec3(lightWorld[0]));
		}

		glm::mat4 lightView = glm::lookAt(center + lightDir, center, upDir);
		glm::mat4 lightProjection = GetDirectionalLightProjection(cameraCorners, lightView);

		return lightProjection * lightView;
	}

	glm::mat4 SceneLighting::GetDirectionalLightProjection(const std::span<const glm::vec3> corners, const glm::mat4& lightView) const
	{
		const DirectionalShadowSettings& settings = m_dirLight->GetShadowSettings();

		glm::vec3 center(0.0f);
		for (const glm::vec3& corner : corners)
		{
			center += corner;
		}
		center /= static_cast<float>(corners.size());

		// A world-space sphere is rotation-invariant. Deriving the ortho size
		// from a light-space AABB instead makes the texel size change as the
		// camera turns, which is visible as shadow popping.
		float radius = 0.01f;
		for (const glm::vec3& corner : corners)
		{
			radius = std::max(radius, glm::distance(center, corner));
		}

		const glm::vec3 centerLightSpace = glm::vec3(lightView * glm::vec4(center, 1.0f));
		const float resolution = glm::max(1.0f, static_cast<float>(settings.Resolution));
		const float texelSize = (radius * 2.0f) / resolution;

		float minZ = std::numeric_limits<float>::max();
		float maxZ = std::numeric_limits<float>::lowest();
		for (const glm::vec3& corner : corners)
		{
			const float lightZ = (lightView * glm::vec4(corner, 1.0f)).z;
			minZ = std::min(minZ, lightZ);
			maxZ = std::max(maxZ, lightZ);
		}

		// Add one texel of margin so floor/ceil snapping cannot clip a corner.
		const float halfSize = radius + texelSize;
		float minX = centerLightSpace.x - halfSize;
		float maxX = centerLightSpace.x + halfSize;
		float minY = centerLightSpace.y - halfSize;
		float maxY = centerLightSpace.y + halfSize;

		const float padding = std::max(0.0f, settings.ZPadding);
		minZ -= padding;
		maxZ += padding;

		const float snappedMinX = std::floor(minX / texelSize) * texelSize;
		const float snappedMaxX = std::ceil(maxX / texelSize) * texelSize;
		const float snappedMinY = std::floor(minY / texelSize) * texelSize;
		const float snappedMaxY = std::ceil(maxY / texelSize) * texelSize;
		const float snappedMinZ = std::floor(minZ / texelSize) * texelSize;
		const float snappedMaxZ = std::ceil(maxZ / texelSize) * texelSize;

		const float nearPlane = -snappedMaxZ;
		const float farPlane = -snappedMinZ;

		return glm::ortho(snappedMinX, snappedMaxX, snappedMinY, snappedMaxY, nearPlane, farPlane);
	}

	void SceneLighting::AddDirectionalLight(IDirectionalLight* light)
	{
		if (!light)
		{
			return;
		}
		m_dirLight = light;
	}

	void SceneLighting::AddPointLight(IPointLight* light)
	{
		if (!light)
		{
			return;
		}

		if (std::find(m_pointLights.begin(), m_pointLights.end(), light) == m_pointLights.end())
		{
			m_pointLights.push_back(light);
		}
	}

	void SceneLighting::AddSpotLight(ISpotLight* light)
	{
		if (!light)
		{
			return;
		}

		if (std::find(m_spotLights.begin(), m_spotLights.end(), light) == m_spotLights.end())
		{
			m_spotLights.push_back(light);
		}
	}

	void SceneLighting::RemoveDirectionalLight(IDirectionalLight* light)
	{
		if (!light || m_dirLight != light)
		{
			return;
		}

		m_dirLight = nullptr;
	}

	void SceneLighting::RemovePointLight(IPointLight* light)
	{
		if (!light)
		{
			return;
		}

		auto it = std::find(m_pointLights.begin(), m_pointLights.end(), light);
		if (it != m_pointLights.end())
		{
			m_pointLights.erase(it);
		}
	}

	void SceneLighting::RemoveSpotLight(ISpotLight* light)
	{
		if (!light)
		{
			return;
		}

		auto it = std::find(m_spotLights.begin(), m_spotLights.end(), light);
		if (it != m_spotLights.end())
		{
			m_spotLights.erase(it);
		}
	}
}
