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
			if (ext == ".wav" || ext == ".mp3" || ext == ".ogg")
				return {0.95f, 0.75f, 0.20f, 1.0f};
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
		const float totalWidth = ImGui::CalcItemWidth();
		const float objectFieldWidth = (std::max)(120.0f, totalWidth - buttonWidth - ImGui::GetStyle().ItemInnerSpacing.x);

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
		dl->AddText(ImVec2(fieldMin.x + iconSize + 6.0f, fieldMin.y + (rowHeight - ImGui::GetTextLineHeight()) * 0.5f - 1.0f), ImGui::GetColorU32(textCol),
			labelText.c_str());

		if (openPicker)
			ImGui::OpenPopup("ObjectPickerPopup");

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
			ImGui::EndDragDropTarget();
		}

		ImGui::PopStyleVar(2);
		ImGui::PopStyleColor(4);

		ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
		if (pickerIcon && ImGui::ImageButton("##picker", (ImTextureID)pickerIcon->GetNativeHandle(), ImVec2(iconSize, iconSize)))
			ImGui::OpenPopup("ObjectPickerPopup");
		else if (!pickerIcon)
		{
			if (ImGui::Button("..."))
				ImGui::OpenPopup("ObjectPickerPopup");
		}

		ImGui::SameLine(0, ImGui::GetStyle().ItemSpacing.x);
		ImGui::TextUnformatted(label ? label : "");

		ImGui::SetNextWindowSize(ImVec2(460.0f, 380.0f), ImGuiCond_Appearing);
		if (ImGui::BeginPopup("ObjectPickerPopup"))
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
			const float cellWidth = 92.0f;
			const float cellHeight = 100.0f;
			float avail = ImGui::GetContentRegionAvail().x;
			int columns = (std::max)(1, (int)(avail / cellWidth));
			int index = 0;

			auto drawTile = [&](const std::string& name, ImTextureID tex, const glm::vec4& tileAccent, bool selected, const std::function<void()>& onClick)
			{
				ImGui::PushID(index++);
				ImGui::BeginGroup();

				ImVec2 cursor = ImGui::GetCursorScreenPos();
				ImVec2 tileMin = cursor;
				ImVec2 tileMax = ImVec2(cursor.x + cellWidth - 6.0f, cursor.y + cellHeight - 6.0f);
				auto* listDl = ImGui::GetWindowDrawList();
				ImU32 bg = selected ? IM_COL32(70, 90, 130, 255) : IM_COL32(40, 40, 42, 255);
				listDl->AddRectFilled(tileMin, tileMax, bg, 4.0f);
				listDl->AddRect(tileMin, tileMax, selected ? IM_COL32(120, 160, 220, 255) : IM_COL32(20, 20, 20, 255), 4.0f);

				ImGui::SetCursorScreenPos(ImVec2(cursor.x + (cellWidth - tileSize) * 0.5f - 3.0f, cursor.y + 6.0f));
				if (tex)
					ImGui::Image(tex, ImVec2(tileSize, tileSize), ImVec2(0, 1), ImVec2(1, 0));

				listDl->AddRectFilled(ImVec2(tileMin.x + 4.0f, tileMax.y - 6.0f), ImVec2(tileMax.x - 4.0f, tileMax.y - 3.0f),
					IM_COL32((int)(tileAccent.r * 255), (int)(tileAccent.g * 255), (int)(tileAccent.b * 255), 255), 2.0f);

				ImGui::SetCursorScreenPos(ImVec2(cursor.x + 4.0f, cursor.y + tileSize + 12.0f));
				ImGui::PushTextWrapPos(cursor.x + cellWidth - 10.0f);
				ImGui::TextUnformatted(name.c_str());
				ImGui::PopTextWrapPos();

				ImGui::SetCursorScreenPos(cursor);
				if (ImGui::InvisibleButton("##tile", ImVec2(cellWidth - 6.0f, cellHeight - 6.0f)))
					onClick();

				ImGui::EndGroup();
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
