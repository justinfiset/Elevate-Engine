
module;

#include <functional>
#include <string_view>
#include "imgui.h"

export module Elevate.Editor.Widgets.SaveStatus;

import Elevate.Editor.Resources;
import Elevate.Editor.Widgets.ToolbarButton;

export namespace Elevate::Editor::Widgets
{
	inline bool DrawSaveButton(bool hasUnsavedChanges, const std::function<void()>& onSave, bool saveFailed = false, bool displayLabel = false)
	{
		const auto& iconPath = saveFailed		   ? Resources::Icons::Light::SaveFailed
							   : hasUnsavedChanges ? Resources::Icons::Light::SavePending
												   : Resources::Icons::Light::Saved;

		const std::string_view tooltip = saveFailed ? "Save failed. Click to retry." : hasUnsavedChanges ? "Save changes" : "All changes saved";

		ToolbarButtonOptions options;
		options.IconPath = iconPath;

		if (displayLabel)
		{
			options.Label = "Save";
			options.Size = ImVec2(138.0f, 40.0f);
		}
		else
		{
			options.Size = ImVec2(40.0f, 40.0f);
		}

		options.Tooltip = tooltip;
		options.IconSize = 24.0f;
		options.IconTextSpacing = 9.0f;

		options.Enabled = hasUnsavedChanges;
		options.ID = "SaveButton";

		return ToolbarButton(options, onSave);
	}
}
