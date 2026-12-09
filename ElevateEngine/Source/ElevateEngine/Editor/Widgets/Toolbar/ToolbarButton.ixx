
module;

#include <imgui.h>

#include <vector>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

export module Elevate.Editor.Widgets.ToolbarButton;

import Elevate.Renderer.Texture;

export namespace Elevate::Editor::Widgets
{
	struct ToolbarButtonOptions
	{
		std::shared_ptr<Texture> Icon = nullptr;
		std::filesystem::path IconPath;

		std::string_view Label;
		std::string_view Tooltip;
		std::string_view ID;

		float IconSize = 24.0f;
		float IconTextSpacing = 8.0f;

		ImVec2 Size = ImVec2(0.0f, 40.0f);

		bool Enabled = true;
	};

	inline bool ToolbarButton(const ToolbarButtonOptions& options, const std::function<void()>& onClick = {})
	{
		constexpr float horizontalPadding = 10.0f;

		// Resolve and cache icon textures.
		auto icon = options.Icon;

		if (!icon && !options.IconPath.empty())
		{
			using CachedIcon = std::pair<std::string, std::shared_ptr<Texture>>;

			static std::vector<CachedIcon> iconCache;

			const auto iconSize = static_cast<uint32_t>(options.IconSize);
			const std::string key = options.IconPath.string() + "#" + std::to_string(iconSize);

			for (const auto& [cachedKey, cachedTexture] : iconCache)
			{
				if (cachedKey.compare(key) == 0)
				{
					icon = cachedTexture;
					break;
				}
			}

			if (!icon)
			{
				const auto metadata = TextureMetadataBuilder::UIIcon(iconSize);
				icon = Texture::CreateFromFile(options.IconPath.string(), metadata);

				if (icon)
				{
					iconCache.emplace_back(key, icon);
				}
			}
		}

		const bool hasIcon = icon != nullptr;
		const bool hasText = !options.Label.empty();

		if (!hasIcon && !hasText)
		{
			return false;
		}

		const float iconSize = options.IconSize;
		const float iconTextSpacing = options.IconTextSpacing;

		const float textWidth = hasText ? ImGui::CalcTextSize(options.Label.data(), options.Label.data() + options.Label.size()).x : 0.0f;

		const float contentWidth = (hasIcon ? iconSize : 0.0f) + (hasIcon && hasText ? iconTextSpacing : 0.0f) + textWidth;

		const float width = options.Size.x > 0.0f ? options.Size.x : contentWidth + horizontalPadding * 2.0f;

		const float height = options.Size.y > 0.0f ? options.Size.y : ImGui::GetFrameHeight();

		ImGui::BeginDisabled(!options.Enabled);

		if (!options.ID.empty())
		{
			ImGui::PushID(options.ID.data(), options.ID.data() + options.ID.size());
		}

		const bool clicked = ImGui::Button("##ToolbarButton", ImVec2(width, height));

		const ImVec2 buttonMin = ImGui::GetItemRectMin();

		float cursorX = buttonMin.x + (width - contentWidth) * 0.5f;
		const float iconY = buttonMin.y + (height - iconSize) * 0.5f;

		if (hasIcon)
		{
			ImGui::GetWindowDrawList()->AddImage((ImTextureID)icon->GetNativeHandle(), ImVec2(cursorX, iconY), ImVec2(cursorX + iconSize, iconY + iconSize));

			cursorX += iconSize;

			if (hasText)
			{
				cursorX += iconTextSpacing;
			}
		}

		if (hasText)
		{
			const float textY = buttonMin.y + (height - ImGui::GetTextLineHeight()) * 0.5f;

			ImGui::GetWindowDrawList()->AddText(
				ImVec2(cursorX, textY), ImGui::GetColorU32(ImGuiCol_Text), options.Label.data(), options.Label.data() + options.Label.size());
		}

		if (!options.Tooltip.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
		{
			ImGui::SetTooltip("%.*s", static_cast<int>(options.Tooltip.size()), options.Tooltip.data());
		}

		if (!options.ID.empty())
		{
			ImGui::PopID();
		}

		ImGui::EndDisabled();

		if (clicked && onClick)
		{
			onClick();
		}

		return clicked;
	}
}
