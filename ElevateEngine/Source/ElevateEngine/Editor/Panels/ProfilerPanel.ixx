
module;

#include <imgui.h>

#include <memory>
#include <string_view>
#include <vector>

export module Elevate.Editor.Panels.ProfilerPanel;

// Core
import Elevate.Core.Profiling;
// Editor
import Elevate.Editor.Resources;
import Elevate.Editor.Panels.EditorPanel;
import Elevate.Editor.Widgets.ToolbarButton;

export namespace Elevate::Editor
{
	class ProfilerPanel : public EditorPanel
	{
	public:
		ProfilerPanel() = default;
		virtual ~ProfilerPanel() = default;

		void ToggleRecording()
		{
			// TODO: Implement recording toggle.
			m_isRecording = !m_isRecording;
		}

		void CaptureFrame()
		{
			m_frames.push_back(Profiler::GetLastFrame());
		}

		void Clear()
		{
			m_frames.clear();
		}

		void OnImGuiRender() override
		{
			EditorPanel::OnImGuiRender();

			ImGui::Begin("Profiler");

			DrawToolbar();

			ImGui::End();
		}

	private:
		void DrawToolbar()
		{
			constexpr float buttonSize = 40.0f;
			constexpr float iconSize = 22.0f;

			Widgets::ToolbarButtonOptions recordingOptions;
			recordingOptions.IconPath = m_isRecording ? Resources::Icons::Light::Pause : Resources::Icons::Light::Play;
			recordingOptions.Tooltip = m_isRecording ? "Pause recording" : "Start recording";
			recordingOptions.IconSize = iconSize;
			recordingOptions.Size = ImVec2(buttonSize, buttonSize);
			recordingOptions.ID = "ToggleRecording";

			Widgets::ToolbarButton(recordingOptions, [this]() { ToggleRecording(); });

			ImGui::SameLine();

			Widgets::ToolbarButtonOptions captureOptions;
			captureOptions.Enabled = Profiler::CanGetFrame();
			captureOptions.IconPath = Resources::Icons::Light::PhotoCamera;
			captureOptions.Tooltip = "Capture current frame";
			captureOptions.IconSize = iconSize;
			captureOptions.Size = ImVec2(buttonSize, buttonSize);
			captureOptions.ID = "CaptureFrame";

			Widgets::ToolbarButton(captureOptions, [this]() { CaptureFrame(); });

			ImGui::SameLine();

			Widgets::ToolbarButtonOptions clearOptions;
			clearOptions.Enabled = !m_frames.empty();
			clearOptions.IconPath = Resources::Icons::Light::Delete;
			clearOptions.Tooltip = "Clear captured frames";
			clearOptions.IconSize = iconSize;
			clearOptions.Size = ImVec2(buttonSize, buttonSize);
			clearOptions.ID = "ClearFrames";

			Widgets::ToolbarButton(clearOptions, [this]() { Clear(); });

			ImGui::Separator();
		}

	private:
		std::vector<const ProfilerFrame*> m_frames;

		bool m_isRecording = false;
	};
}
