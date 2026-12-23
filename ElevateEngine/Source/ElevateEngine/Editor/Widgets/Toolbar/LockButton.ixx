module;

#include <functional>
#include <string_view>
#include <string>
#include "imgui.h"

export module Elevate.Editor.Widgets.LockButton;

import Elevate.Editor.Resources;
import Elevate.Editor.Widgets.ToolbarButton;

export namespace Elevate::Editor::Widgets
{
	inline bool DrawLockButton(bool isLocked, const std::function<void()>& onToggleLock, std::string_view subjectName = "Item")
	{
		const auto& iconPath = isLocked ? Resources::Icons::Light::Lock : Resources::Icons::Light::LockOpen;
		std::string tooltip = isLocked ? "Unlock" : "Lock";
		tooltip += " ";
		tooltip += subjectName;

		ToolbarButtonOptions options;
		options.IconPath = iconPath;
		options.Tooltip = tooltip;
		options.IconSize = 24.0f;
		options.IconTextSpacing = 9.0f;
		options.Size = ImVec2(40.0f, 40.0f);
		options.ID = "LockButton";

		if (isLocked)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.38f, 0.27f, 0.10f, 0.75f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.52f, 0.36f, 0.12f, 0.90f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.65f, 0.43f, 0.13f, 1.0f));
		}

		const bool clicked = ToolbarButton(options, onToggleLock);

		if (isLocked)
		{
			ImGui::PopStyleColor(3);
		}

		return clicked;
	}
}
