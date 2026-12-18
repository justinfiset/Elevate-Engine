module;

#include <algorithm>
#include <cctype>
#include <functional>
#include <memory>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <vector>

#include <glm/glm.hpp>
#include <imgui.h>

export module Elevate.Editor.Widgets.ObjectReferenceField;

import Elevate.Foundations.Guid;
import Elevate.Core.Application;
import Elevate.Core.Objects.Object;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Scene;
import Elevate.Core.Assets.Asset;
import Elevate.Core.Assets.AssetRegistry;
import Elevate.Editor.Resources;
import Elevate.Editor.DragDrop;
import Elevate.Editor.Renderer.AssetPreviewSystem;
import Elevate.Renderer.Texture;

export namespace Elevate::Editor::Widgets
{
	inline bool ObjectReferenceField(const char* label, IEEObjectPtr* objPtr, std::type_index targetType)
	{
		if (!objPtr)
		{
			ImGui::TextColored(ImVec4(1, 0, 0, 1), "[Null Data EEObjectPtr] %s", label ? label : "");
			return false;
		}

		bool changed = false;
		const Guid guid = objPtr->GetGuid();
		auto* assetEntry = AssetRegistry::GetEntry(guid);

		std::shared_ptr<EEObject> resolved = nullptr;
		if (guid.IsValid())
		{
			resolved = Detail::ResolveSceneObjectHelper(guid);
		}

		std::string displayName = "None";
		if (guid.IsValid() || resolved)
		{
			if (assetEntry)
				displayName = assetEntry->AssetName;
			else if (resolved)
				displayName = resolved->GetName();
			else
				displayName = "Missing Reference";
		}

		const bool isGameObjectTarget = targetType == typeid(GameObject);
		const std::string targetTypeName = isGameObjectTarget ? "GameObject" : std::string(targetType.name());

		auto accentForExt = [](const std::string& ext) -> glm::vec4
		{
			if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" || ext == ".hdr")
				return {0.70f, 0.35f, 0.80f, 1.0f};
			if (ext == ".glb" || ext == ".gltf" || ext == ".fbx" || ext == ".obj")
				return {0.30f, 0.65f, 0.95f, 1.0f};
			if (ext == ".mat")
				return {0.90f, 0.55f, 0.20f, 1.0f};
			if (ext == ".eescene")
				return {0.35f, 0.75f, 0.45f, 1.0f};
			if (ext == ".wwbank")
				return {0.85f, 0.55f, 0.20f, 1.0f};
			if (ext == ".wav" || ext == ".mp3" || ext == ".ogg" || ext == ".wwevent")
				return ext == ".wwevent" ? glm::vec4{0.20f, 0.65f, 0.85f, 1.0f} : glm::vec4{0.95f, 0.75f, 0.20f, 1.0f};
			return {0.45f, 0.62f, 0.95f, 1.0f};
		};

		glm::vec4 accent = isGameObjectTarget ? glm::vec4(0.35f, 0.75f, 0.45f, 1.0f) : glm::vec4(0.45f, 0.62f, 0.95f, 1.0f);
		if (assetEntry)
		{
			accent = accentForExt(assetEntry->FilePath.extension().string());
		}

		const TextureMetadata iconMeta = TextureMetadataBuilder::UIIcon(48);
		static auto pickerIcon = Texture::CreateFromFile(Resources::Icons::Light::Adjust, iconMeta);
		static auto noneIcon = Texture::CreateFromFile(Resources::Icons::Light::Block, iconMeta);

		ImGui::PushID(label ? label : "##objref");

		const float rowHeight = ImGui::GetFrameHeight();
		const float iconSize = rowHeight;
		const float buttonWidth = iconSize + 6.0f;
		const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
		const float totalWidth = ImGui::CalcItemWidth();
		const float objectFieldWidth = (std::max)(100.0f, totalWidth - (buttonWidth * 2.0f) - (spacing * 2.0f));

		auto elideText = [](const std::string& text, float maxWidth) -> std::string
		{
			if (maxWidth <= 0.0f)
			{
				return {};
			}
			if (ImGui::CalcTextSize(text.c_str()).x <= maxWidth)
			{
				return text;
			}
			const char* ellipsis = "...";
			const float ellipsisW = ImGui::CalcTextSize(ellipsis).x;
			if (maxWidth <= ellipsisW)
			{
				return ellipsis;
			}
			std::string out = text;
			while (!out.empty() && ImGui::CalcTextSize(out.c_str()).x + ellipsisW > maxWidth)
			{
				out.pop_back();
			}
			return out + ellipsis;
		};

		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.16f, 0.17f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.20f, 0.22f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.23f, 0.23f, 0.26f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.10f, 0.10f, 0.10f, 1.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);

		const bool openPicker = ImGui::Button("##objfield", ImVec2(objectFieldWidth, rowHeight));
		const ImVec2 fieldMin = ImGui::GetItemRectMin();
		const ImVec2 fieldMax = ImGui::GetItemRectMax();
		auto* dl = ImGui::GetWindowDrawList();

		ImTextureID iconTex = noneIcon ? (ImTextureID)noneIcon->GetNativeHandle() : (ImTextureID)0;
		if (std::shared_ptr<Asset> resolvedAsset = std::dynamic_pointer_cast<Asset>(resolved))
		{
			auto previewSystem = Application::Get().GetServices().Resolve<AssetPreviewSystem>();
			if (previewSystem)
			{
				if (void* preview = previewSystem->GetPreview(resolvedAsset, 64))
				{
					iconTex = (ImTextureID)preview;
				}
			}
		}
		else if (resolved && isGameObjectTarget)
		{
			if (pickerIcon)
				iconTex = (ImTextureID)pickerIcon->GetNativeHandle();
		}

		const float pad = 3.0f;
		if (iconTex)
		{
			dl->AddImage(iconTex, ImVec2(fieldMin.x + pad, fieldMin.y + pad), ImVec2(fieldMin.x + pad + iconSize - pad * 2.0f, fieldMax.y - pad), ImVec2(0, 1),
				ImVec2(1, 0));
		}

		dl->AddRectFilled(ImVec2(fieldMin.x + iconSize + 2.0f, fieldMax.y - 3.0f), ImVec2(fieldMax.x - 4.0f, fieldMax.y - 1.0f),
			IM_COL32((int)(accent.r * 255), (int)(accent.g * 255), (int)(accent.b * 255), 255), 2.0f);

		const std::string labelText = (guid.IsValid() || resolved) ? displayName : std::string("None (") + targetTypeName + ")";
		ImGuiStyle& style = ImGui::GetStyle();
		ImVec4 textCol = (guid.IsValid() || resolved) ? style.Colors[ImGuiCol_Text] : style.Colors[ImGuiCol_TextDisabled];
		if (!resolved && guid.IsValid())
			textCol = ImVec4(0.95f, 0.55f, 0.25f, 1.0f);
		const float textX = fieldMin.x + iconSize + 6.0f;
		const float textY = fieldMin.y + (rowHeight - ImGui::GetTextLineHeight()) * 0.5f - 1.0f;
		const std::string clippedLabel = elideText(labelText, (fieldMax.x - 6.0f) - textX);
		dl->AddText(ImVec2(textX, textY), ImGui::GetColorU32(textCol), clippedLabel.c_str());

		if (openPicker)
			ImGui::OpenPopup("Select Object##ObjectPickerPopup");

		if (ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("GAMEOBJECT_HIERARCHY"))
			{
				if (payload->IsDelivery() && isGameObjectTarget)
				{
					GameObject* draggedObject = *static_cast<GameObject**>(payload->Data);
					if (draggedObject)
					{
						objPtr->SetObject(draggedObject->GetShared());
						changed = true;
					}
				}
			}

			bool delivered = false;
			if (const EditorPayload* editorPayload = EditorDragDrop::AcceptPayload(0, &delivered))
			{
				if (delivered && !isGameObjectTarget && editorPayload->HasAssets())
				{
					for (const Guid& candidateGuid : editorPayload->AssetGuids)
					{
						if (const auto* candidateEntry = AssetRegistry::GetEntry(candidateGuid); candidateEntry && candidateEntry->TypeIndex == targetType)
						{
							objPtr->SetGuid(candidateGuid);
							changed = true;
							break;
						}
					}
				}
			}
			ImGui::EndDragDropTarget();
		}

		ImGui::PopStyleVar(2);
		ImGui::PopStyleColor(4);

		ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
		if (pickerIcon && ImGui::ImageButton("##picker", (ImTextureID)pickerIcon->GetNativeHandle(), ImVec2(iconSize, iconSize)))
			ImGui::OpenPopup("Select Object##ObjectPickerPopup");
		else if (!pickerIcon)
		{
			if (ImGui::Button("..."))
				ImGui::OpenPopup("Select Object##ObjectPickerPopup");
		}

		ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
		const bool hasReference = guid.IsValid() || resolved;
		ImGui::BeginDisabled(!hasReference);
		const bool clearPressed = ImGui::Button("x##clearref", ImVec2(buttonWidth, rowHeight));
		ImGui::EndDisabled();
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && hasReference)
		{
			ImGui::SetTooltip("Clear reference");
		}
		if (clearPressed)
		{
			objPtr->ResetObject();
			changed = true;
		}

		ImGui::SameLine(0, ImGui::GetStyle().ItemSpacing.x);
		ImGui::TextUnformatted(label ? label : "");

		ImGui::SetNextWindowSize(ImVec2(480.0f, 400.0f), ImGuiCond_Appearing);
		bool pickerOpen = true;
		if (ImGui::BeginPopupModal("Select Object##ObjectPickerPopup", &pickerOpen, ImGuiWindowFlags_NoSavedSettings))
		{
			static char searchBuf[128] = {};
			static const void* searchOwner = nullptr;
			if (searchOwner != (const void*)objPtr)
			{
				searchOwner = (const void*)objPtr;
				searchBuf[0] = '\0';
			}

			ImGui::Text("%s", label ? label : "Object");
			ImGui::SameLine();
			ImGui::TextDisabled("(%s)", targetTypeName.c_str());
			ImGui::Separator();

			ImGui::SetNextItemWidth(-1.0f);
			ImGui::InputTextWithHint("##objsearch", "Search...", searchBuf, sizeof(searchBuf));

			auto matchesSearch = [&](const std::string& name) -> bool
			{
				if (searchBuf[0] == '\0')
					return true;
				std::string hay = name;
				std::string needle = searchBuf;
				std::transform(hay.begin(), hay.end(), hay.begin(), [](unsigned char c) { return (char)std::tolower(c); });
				std::transform(needle.begin(), needle.end(), needle.begin(), [](unsigned char c) { return (char)std::tolower(c); });
				return hay.find(needle) != std::string::npos;
			};

			if (ImGui::Button("None"))
			{
				objPtr->ResetObject();
				changed = true;
				ImGui::CloseCurrentPopup();
			}
			ImGui::SameLine();
			ImGui::TextDisabled("Clear reference");

			ImGui::Separator();
			ImGui::BeginChild("##objpicker_list", ImVec2(0, 0), false);

			const float tileSize = 64.0f;
			const float cellWidth = 96.0f;
			const float cellHeight = 100.0f;
			const float tileWidth = cellWidth - 6.0f;
			const float tileHeight = cellHeight - 6.0f;
			float avail = ImGui::GetContentRegionAvail().x;
			int columns = (std::max)(1, (int)(avail / cellWidth));
			int index = 0;

			auto drawTile = [&](const std::string& name, ImTextureID tex, const glm::vec4& tileAccent, bool selected, const std::function<void()>& onClick)
			{
				ImGui::PushID(index++);

				const ImVec2 cursor = ImGui::GetCursorScreenPos();
				const ImVec2 tileMin = cursor;
				const ImVec2 tileMax = ImVec2(cursor.x + tileWidth, cursor.y + tileHeight);
				auto* listDl = ImGui::GetWindowDrawList();

				if (ImGui::InvisibleButton("##tile", ImVec2(tileWidth, tileHeight)))
					onClick();
				const bool hovered = ImGui::IsItemHovered();

				ImU32 bg = selected ? IM_COL32(70, 90, 130, 255) : (hovered ? IM_COL32(52, 52, 56, 255) : IM_COL32(40, 40, 42, 255));
				listDl->AddRectFilled(tileMin, tileMax, bg, 4.0f);
				listDl->AddRect(tileMin, tileMax, selected ? IM_COL32(120, 160, 220, 255) : IM_COL32(20, 20, 20, 255), 4.0f);

				if (tex)
				{
					const ImVec2 imgMin(cursor.x + (tileWidth - tileSize) * 0.5f, cursor.y + 6.0f);
					const ImVec2 imgMax(imgMin.x + tileSize, imgMin.y + tileSize);
					listDl->AddImage(tex, imgMin, imgMax, ImVec2(0, 1), ImVec2(1, 0));
				}

				listDl->AddRectFilled(ImVec2(tileMin.x + 4.0f, tileMax.y - 6.0f), ImVec2(tileMax.x - 4.0f, tileMax.y - 3.0f),
					IM_COL32((int)(tileAccent.r * 255), (int)(tileAccent.g * 255), (int)(tileAccent.b * 255), 255), 2.0f);

				const std::string elidedName = elideText(name, tileWidth - 8.0f);
				const float textW = ImGui::CalcTextSize(elidedName.c_str()).x;
				const float textX = cursor.x + (std::max)(4.0f, (tileWidth - textW) * 0.5f);
				const float textY = cursor.y + tileSize + 10.0f;
				listDl->AddText(ImVec2(textX, textY), ImGui::GetColorU32(ImGuiCol_Text), elidedName.c_str());

				if (hovered && elidedName != name)
				{
					ImGui::SetTooltip("%s", name.c_str());
				}

				ImGui::PopID();

				int col = (index - 1) % columns;
				if (col != columns - 1)
					ImGui::SameLine();
			};

			bool hasOptions = false;

			for (auto& assetGuid : AssetRegistry::GetAssetsOfType(targetType))
			{
				auto* entry = AssetRegistry::GetEntry(assetGuid);
				if (!entry || !matchesSearch(entry->AssetName))
					continue;

				hasOptions = true;
				glm::vec4 tileAccent = accentForExt(entry->FilePath.extension().string());

				ImTextureID tex = noneIcon ? (ImTextureID)noneIcon->GetNativeHandle() : (ImTextureID)0;
				auto previewSystem = Application::Get().GetServices().Resolve<AssetPreviewSystem>();
				if (previewSystem)
				{
					if (void* preview = previewSystem->GetPreview(assetGuid, 64))
						tex = (ImTextureID)preview;
				}

				const bool selected = (guid == assetGuid);
				drawTile(entry->AssetName, tex, tileAccent, selected,
					[&]()
					{
						objPtr->SetGuid(assetGuid);
						changed = true;
						ImGui::CloseCurrentPopup();
					});
			}

			if (isGameObjectTarget)
			{
				auto sceneManager = Application::Get().GetServices().Resolve<SceneManager>();
				if (sceneManager)
				{
					for (auto sceneIt = sceneManager->begin(); sceneIt != sceneManager->end(); ++sceneIt)
					{
						const auto& scene = *sceneIt;
						if (!scene || scene->GetType() != SceneType::RuntimeScene)
							continue;

						for (const auto& root : scene->GetRootObjects())
						{
							std::vector<EEObjectPtr<GameObject>> stack;
							stack.push_back(root);

							while (!stack.empty())
							{
								EEObjectPtr<GameObject> current = stack.back();
								stack.pop_back();
								if (!current)
									continue;

								std::string name = current->GetName();
								if (!matchesSearch(name))
								{
									for (const auto& child : current->GetChilds())
										stack.push_back(child);
									continue;
								}

								hasOptions = true;
								const bool selected = (guid == current->GetGuid());
								drawTile(name, pickerIcon ? (ImTextureID)pickerIcon->GetNativeHandle() : (ImTextureID)0, glm::vec4(0.35f, 0.75f, 0.45f, 1.0f),
									selected,
									[&]()
									{
										objPtr->SetObject(current.ToShared());
										changed = true;
										ImGui::CloseCurrentPopup();
									});

								for (const auto& child : current->GetChilds())
									stack.push_back(child);
							}
						}
					}
				}
			}

			if (!hasOptions)
				ImGui::TextDisabled("No compatible objects found.");

			ImGui::EndChild();
			ImGui::EndPopup();
		}

		ImGui::PopID();
		return changed;
	}
}
