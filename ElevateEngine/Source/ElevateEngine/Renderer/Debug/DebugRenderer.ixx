module;

#ifdef EE_EDITOR_BUILD
#include <cstdint>
#include <vector>
#include <memory>
#include <glm/glm.hpp>
#endif

export module Elevate.Renderer.Debug.DebugRenderer;

#ifdef EE_EDITOR_BUILD
import Elevate.Renderer.Shaders;
import Elevate.Renderer.VertexArray;
import Elevate.Renderer.Buffers;
export import Elevate.Renderer.Debug.Types;
#endif

export namespace Elevate
{
	struct DebugVertex
	{
#ifdef EE_EDITOR_BUILD
		glm::vec3 Position;
		glm::vec4 Color;
#endif
	};

	struct DebugLineData
	{
#ifdef EE_EDITOR_BUILD
		glm::vec3 Start;
		glm::vec3 End;
		glm::vec4 Color;
#endif
	};

#ifdef EE_EDITOR_BUILD
	class DebugRenderer
	{
	public:
		static void Init();
		static void Shutdown();
		static void Render();

		static void AddDebugLine(DebugLineData line);
		static void AddDebugCone(const glm::vec3& origin, const glm::vec3& direction, float radius, float range, uint16_t segmentCount, const glm::vec4& color);
		static void AddDebugCube(const glm::vec3& origin, const glm::vec3& extent, const glm::vec4& color, glm::vec3 up = {0.0f, 1.0f, 0.0f},
			const glm::vec3& left = {-1.0f, 0.0f, 0.0f});
		static void AddDebugSphere(const glm::vec3& center, float radius, const glm::vec4& color, uint16_t segments = 20, uint16_t rings = 10);
		static void AddDebugCapsule(const glm::vec3& center, float radius, float halfHeight, const glm::vec4& color, glm::vec3 up = {0.0f, 1.0f, 0.0f},
			uint16_t segments = 16, uint16_t capRings = 6);

	private:
		static DebugRenderer& Get()
		{
			static DebugRenderer Instance;
			return Instance;
		}

	private:
		static void AppendDebugLine(const DebugLineData& line);
		static void UploadDebugLines();

		void InternalInit();
		void InternalShutdown();
		void InternalRender();

		// Line debugger
		void InitLineRender();
		void ClearDebugLines();

	private:
		std::shared_ptr<Shader> m_lineShader;
		std::shared_ptr<VertexArray> m_lineArray;
		std::shared_ptr<VertexBuffer> m_lineBuffer;
		std::vector<DebugVertex> m_debugLineArray;
	};
#else
	// Empty declaration when building the game
	class DebugRenderer
	{
	public:
		static void Init()
		{
		}
		static void Shutdown()
		{
		}
		static void Render()
		{
		}
		static void AddDebugLine(DebugLineData line)
		{
		}
	};
#endif
}