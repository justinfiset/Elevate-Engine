
module;

#include <imgui.h>

export module Elevate.Editor.Widgets.IconMenuItem;

export namespace Elevate::Editor::Widgets
{
	bool IconMenuItem(const char* label, ImTextureID icon, bool enabled = true)
	{
		const float iconSize = ImGui::GetFontSize();

		ImGui::BeginDisabled(!enabled);

		ImGui::Image(icon, ImVec2(iconSize, iconSize));
		ImGui::SameLine(0.0f, 8.0f);

		const bool clicked = ImGui::MenuItem(label);

		ImGui::EndDisabled();

		return clicked;
	}

	bool IconBeginMenu(const char* label, ImTextureID icon, bool enabled = true)
	{
		const float iconSize = ImGui::GetFontSize();

		if (!enabled)
		{
			ImGui::BeginDisabled();

			ImGui::Image(icon, ImVec2(iconSize, iconSize));
			ImGui::SameLine(0.0f, 8.0f);

			ImGui::TextUnformatted(label);

			ImGui::EndDisabled();
			return false;
		}

		ImGui::Image(icon, ImVec2(iconSize, iconSize));
		ImGui::SameLine(0.0f, 8.0f);

		return ImGui::BeginMenu(label);
	}
}
