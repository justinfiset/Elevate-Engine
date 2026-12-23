module;

#include <filesystem>

export module Elevate.Editor.Renderer.Thumbnail.ProjectThumbnailCapture;

#ifdef EE_EDITOR_BUILD

export namespace Elevate
{
	class ProjectThumbnailCapture
	{
	public:
		static std::filesystem::path GetThumbnailPath();

		/// Polls in-flight async GPU readback and schedules periodic non-blocking captures.
		/// Must be called on the render/main thread after Renderer::RenderFrame() and before
		/// ScenePanel rescales the main framebuffer.
		static void Update();

		/// Triggers a non-blocking capture on the current frame (or defers if busy).
		static void Capture();

		/// Marks a deferred non-blocking capture to run on the next rendered editor frame.
		static void RequestCapture();

		/// Synchronously captures and writes the final thumbnail (intended for exit/shutdown).
		static void CaptureNow();

		/// Waits for any pending disk write and releases GPU resources while the GL context is alive.
		static void Shutdown();
	};
}

#endif // EE_EDITOR_BUILD
