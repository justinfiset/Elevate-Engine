module;

#include <array>
#include <memory>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

export module Elevate.Renderer.Renderer;

import Elevate.Core.Scene;
import Elevate.Renderer.VertexArray;
import Elevate.Renderer.Cubemap;
export import Elevate.Renderer.RendererAPI;
import Elevate.Renderer.Scene.Lighting;
import Elevate.Renderer.Scene.Environment;
import Elevate.Renderer.Shaders;
export import Elevate.Renderer.RenderState;
import Elevate.Renderer.Camera;
import Elevate.Renderer.Texture;
import Elevate.Renderer.Framebuffers;
import Elevate.Renderer.Commands.RenderCommand;
import Elevate.Renderer.Commands.RenderBucket;
import Elevate.Renderer.Commands.RenderCommandQueue;
import Elevate.Renderer.Materials.Material;
import Elevate.Renderer.Meshes.Mesh;

constexpr uint8_t SHADOW_CASCADE_COUNT = 4;
constexpr uint8_t SHADOW_MAP_SLOT = 15 - SHADOW_CASCADE_COUNT;

export namespace Elevate
{
	struct RendererStorage
	{
		glm::mat4 View;
		glm::mat4 Projection;
		glm::mat4 ViewProj;
		glm::mat4 InverseView;
		glm::mat4 InverseProjection;

		std::array<glm::mat4, SHADOW_CASCADE_COUNT> LightSpaceMatrices;
		std::array<float, SHADOW_CASCADE_COUNT> CascadeSplitDepths;

		glm::vec3 CameraPosition;
		const SceneLighting* ActiveLighting = nullptr;
		const Cubemap* ActiveCubemap = nullptr;
	};

	class Renderer
	{
	public:
		using APIFactory = std::unique_ptr<RendererAPI> (*)();

		static void SetAPIFactory(APIFactory factory)
		{
			s_apiFactory = factory;
		}
		static std::unique_ptr<RendererAPI> CreateAPI();

		inline static RendererAPI::GraphicAPI GetAPI()
		{
			return RendererAPI::GetAPI();
		}

		static void Init(uint32_t width, uint32_t height);
		static void Shutdown();
		static void SetScreenSpaceReflectionsEnabled(bool enabled)
		{
			s_ssrEnabled = enabled;
		}
		static bool AreScreenSpaceReflectionsEnabled()
		{
			return s_ssrEnabled;
		}

	private:
		static void InitShadowRenderer();
		static void InitLightingRenderer(uint32_t width, uint32_t height);
		static void InitSSAORenderer(uint32_t width, uint32_t height);
		static void InitSSRRenderer(uint32_t width, uint32_t height);
		static void InitBloomRenderer(uint32_t width, uint32_t height);
		static void InitBloomFramebuffers(uint32_t width, uint32_t height);

	public:
		// RENDER API STATIC WRAPPER
		static void BeginFrame(const std::shared_ptr<Scene> scene, Camera& cam, Framebuffer* target = nullptr);
		static void RenderFrame();
		static void Present(uint32_t width, uint32_t height);

		// Performant function to bind a shader and to minimize API calls
		static bool BindShader(const std::shared_ptr<Shader>& shader); // Return true if the shader just changed
		static void ApplySystemUniforms(const std::shared_ptr<Shader>& shader);
		static void SetClearColor(const glm::vec4& color);
		static void Clear();
		static void ClearDepth();
		static void FlushBuffers();
		static void SetViewport(int x, int y, int width, int height);
		static void SetScissorEnabled(bool enabled);
		static void SetScissor(int x, int y, int width, int height);
		static void DrawArray(const VertexArray* vao, DrawPrimitiveType primitive = DrawPrimitiveType::Triangles);
		static void DrawArray(const std::shared_ptr<VertexArray>& vao, DrawPrimitiveType primitive = DrawPrimitiveType::Triangles);
		static void PushRenderState(const RenderState& newState);

		static const RendererStorage& GetFrameData();
		static bool HasMainFrameBegun();

		static Framebuffer& GetMainFramebuffer();
		static Framebuffer& GetDirectionalFrameBuffer(uint32_t index);

		/// <summary>
		/// Immediately processes a RenderCommand, bypassing the render buckets.
		/// Do not use directly unless you know what you are doing: prefer Submit or SubmitMesh,
		/// which queue the command so it is sorted and executed at the right point in the frame.
		/// </summary>
		/// <param name="command">The RenderCommand to process at this exact instant.</param>
		static void Dispatch(const RenderCommand& command);

		/// <summary>
		/// Queues a RenderCommand in the given bucket. The command is not executed here;
		/// it runs later when the bucket is flushed during the frame's render pass.
		/// </summary>
		/// <param name="type">The bucket the command is queued in (e.g. opaque, transparent). It determines the draw order and the render state the command is executed with.</param>
		/// <param name="command">The RenderCommand to queue into the bucket.</param>
		static void Submit(RenderBucketType type, const RenderCommand& command);

		/// <summary>
		/// Queues a draw of a mesh with a material and a transform. Builds the RenderCommand
		/// and submits it to the bucket matching the material.
		/// </summary>
		/// <param name="vao">The vertex array of the mesh to draw.</param>
		/// <param name="material">The material used to draw the mesh (shader, textures and uniforms).</param>
		/// <param name="transform">The model-to-world matrix applied to the mesh.</param>
		static void SubmitMesh(const std::shared_ptr<VertexArray>& vao, const MaterialPtr& material, const glm::mat4& transform);

		// Textures
		static void BindTexture(const std::shared_ptr<Texture>& texture, uint8_t slot = 0);

		static void InvalidateStateCache();

	private:
		static void RenderShaowMaps();
		static void RenderSkybox();
		static void RenderGeometry();
		static void RenderLighting();
		static void RenderSSAO();
		static void RenderSSR();
		static void RenderBloom();
		static void RenderComposition();
#ifdef EE_EDITOR_BUILD
		static void RenderEditor();
#endif

		static void DrawStack();
		static void ClearStack();

	private:
		static APIFactory s_apiFactory;
		static std::unique_ptr<RendererAPI> s_API;
		static RenderCommandQueue s_commands;

		static Mesh s_fullscreenQuad;

		// Current States
		static RendererStorage s_data;
		static RenderState s_currentState;
		static uint32_t s_currentShaderID;
		static uintptr_t s_textures[];

		// Framebuffer
		static std::unique_ptr<Framebuffer> s_geometryFramebuffer;
		static std::unique_ptr<Framebuffer> s_mainFramebuffer;
		static Framebuffer* s_renderTarget;

		// Shadow Mapping
		static std::shared_ptr<Shader> s_shadowShader;
		static std::array<std::unique_ptr<Framebuffer>, SHADOW_CASCADE_COUNT> s_directionalShadowMaps;

		// Liighting
		static std::unique_ptr<Framebuffer> s_lightPassFramebuffer;
		static std::shared_ptr<Shader> s_lightPassShader;
		static std::unique_ptr<Framebuffer> s_ssrFramebuffer;
		static std::shared_ptr<Shader> s_ssrShader;
		static bool s_ssrEnabled;

		// SSAO
		static std::vector<glm::vec3> s_ssaoKernel;
		static std::shared_ptr<Shader> s_ssaoShader;
		static std::unique_ptr<Elevate::Framebuffer> s_ssaoFramebuffer;
		static std::shared_ptr<Shader> s_ssaoBlurShader;
		static std::unique_ptr<Framebuffer> s_ssaoBlurFramebuffer;
		static std::shared_ptr<Texture> s_ssaoNoiseTexture;

		// Bloom
		static std::vector<std::unique_ptr<Framebuffer>> s_bloomMipChain;
		static std::shared_ptr<Shader> s_bloomDownsampleShader;
		static std::shared_ptr<Shader> s_bloomUpsampleShader;

		// Composition
		static std::shared_ptr<Shader> s_compositionShader;
	};
}
