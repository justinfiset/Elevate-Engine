module;

#include <algorithm>
#include <cctype>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/gtx/matrix_decompose.hpp>

#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

module Elevate.Editor.Panels.AnalyserPanel;

#ifdef EE_EDITOR_BUILD

// Foundations
import Elevate.Foundations.Shell;
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Enums;
import Elevate.Foundations.Guid;
// Core
import Elevate.Core.Application;
import Elevate.Core.Scene;
import Elevate.Core.Objects.Object;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Types.TypeRegistry;
import Elevate.Core.Types.TypeField;
import Elevate.Core.Assets.Asset;
import Elevate.Core.Assets.AssetRegistry;
// Renderer
import Elevate.Renderer.Texture;
// Editor
import Elevate.Editor.Selection;
import Elevate.Editor.Resources;
import Elevate.Editor.Layer;
import Elevate.Editor.Types.EditorTypeTrait;
import Elevate.Editor.Commands.ComponentCommand;
import Elevate.Editor.Panels.AssetBrowserPanel;
import Elevate.Editor.Renderer.AssetPreviewSystem;
import Elevate.Editor.DragDrop;
// Widgets
import Elevate.Editor.Widgets.LockButton;
import Elevate.Editor.Widgets.CollapsingHeader;
import Elevate.Editor.Widgets.InputField;
import Elevate.Editor.Widgets.SaveStatus;
import Elevate.Editor.Widgets.ToolbarButton;
import Elevate.Theme;

Elevate::Editor::AnalyserPanel::AnalyserPanel()
{
	const TextureMetadata iconMeta = TextureMetadataBuilder::UIIcon(48);
	pickerIcon = Texture::CreateFromFile(Resources::Icons::Light::Adjust, iconMeta);
	noneIcon = Texture::CreateFromFile(Resources::Icons::Light::Block, iconMeta);
	navigateToIcon = Texture::CreateFromFile(Resources::Icons::Light::ArrowTopRight, iconMeta);
}

void Elevate::Editor::AnalyserPanel::OnImGuiRender()
{
	EditorPanel::OnImGuiRender();

	ImGui::Begin("Analyse");

	std::shared_ptr<EEObject> selected = Selection::GetSelectedObject().lock();

	const bool selectionChanged = m_previousSelection.lock() != selected;

	if (selectionChanged)
	{
		m_previousSelection = selected;

		m_saveFailed = false;
		m_hasSavedChanges = false;
	}

	std::shared_ptr<GameObject> obj = nullptr;
	if (selected)
	{
		obj = std::dynamic_pointer_cast<GameObject>(selected);
	}

	RenderSelectionToolbar(selected);

	if (obj)
	{
		// Serialisation of the tranform and all other components
		glm::vec4 color = EECategory("Transform").GetCategoryColor() * 0.6f;

		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1);
		ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(color.r + 0.3f, color.g + 0.3f, color.b + 0.3f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(color.r, color.g, color.b, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(color.r + 0.1f, color.g + 0.1f, color.b + 0.1f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(color.r + 0.2f, color.g + 0.2f, color.b + 0.2f, 1.0f));

		RenderComponentLayout(obj->GetTransform().GetLayout());

		ImGui::PopStyleVar();

		// TODO REMOVE AND / OR CHECK IF THE GAMEOBJECT IS DIFFERENT, THIS IS A COSTLY OPERATION FOR EACH FRAME
		m_alredyAddedComponents.clear();

		std::map<EECategory, std::vector<Component*>> m_sortedComponents;
		for (Component* comp : obj->GetComponents())
		{
			m_sortedComponents[comp->GetCategory()].push_back(comp);
			m_alredyAddedComponents.push_back(comp->GetTypeIndex());
		}

		for (std::pair<EECategory, std::vector<Component*>> entry : m_sortedComponents)
		{
			const std::string& categoryName = entry.first.GetName();

			glm::vec4 color = entry.first.GetCategoryColor();
			ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1);
			ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(color.r + 0.3f, color.g + 0.3f, color.b + 0.3f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(color.r, color.g, color.b, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(color.r + 0.1f, color.g + 0.1f, color.b + 0.1f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(color.r + 0.2f, color.g + 0.2f, color.b + 0.2f, 1.0f));
			if (ImGui::CollapsingHeader(categoryName.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
			{
				ImGui::PopStyleColor(4);
				ImGui::PopStyleVar();

				for (Component* comp : entry.second)
				{
					if (comp)
					{
						RenderComponent(comp);
					}
				}
			}
			else
			{
				ImGui::PopStyleColor(4);
				ImGui::PopStyleVar();
			}
		}

		if (ImGui::Button("Add Component", ImVec2(ImGui::GetContentRegionAvail().x, 0)))
		{
			ImGui::OpenPopup("AddComponentPopup");
		}

		if (ImGui::BeginPopup("AddComponentPopup"))
		{
			ImGui::Text("Add component :");
			ImGui::Separator();

			CategoryMenu root;
			for (auto& pair : TypeRegistry::GetEntries())
			{
				InsertCategory(root, pair.second);
			}

			std::shared_ptr<EEObject> obj = Selection::GetSelectedObject().lock();
			if (auto gameObject = std::dynamic_pointer_cast<GameObject>(obj))
			{
				for (auto& cat : root.childs)
				{
					DrawCategoryMenu(cat, gameObject);
				}

				DrawCategoryChildren(root, gameObject);
			}
			ImGui::EndPopup();
		}
	}
	else if (selected)
	{
		auto asset = std::dynamic_pointer_cast<Asset>(selected);

		bool changed = false;
		const auto layout = selected->GetLayout();

		for (const auto& field : layout)
		{
			changed |= RenderField(field);
		}

		if (changed && asset)
		{
			asset->MarkModified();
		}

		if (asset)
		{
			ImGui::EndChild();

			ImGui::PopStyleColor();
			ImGui::PopStyleVar();
		}
	}
	ImGui::End();
}

void Elevate::Editor::AnalyserPanel::RenderSelectionToolbar(const std::shared_ptr<EEObject>& selected)
{
	if (!selected)
	{
		return;
	}

	auto asset = std::dynamic_pointer_cast<Asset>(selected);

	if (asset)
	{
		const ImVec4 borderColor = m_saveFailed		   ? ImVec4(0.85f, 0.25f, 0.25f, 1.0f)
								   : asset->IsDirty()  ? ImVec4(0.95f, 0.70f, 0.20f, 1.0f)
								   : m_hasSavedChanges ? ImVec4(0.25f, 0.75f, 0.40f, 1.0f)
													   : ImGui::GetStyle().Colors[ImGuiCol_Border];

		ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.5f);
		ImGui::PushStyleColor(ImGuiCol_Border, borderColor);

		ImGui::BeginChild("AssetProperties", ImVec2(0, 0), ImGuiChildFlags_Borders);
	}

	const float buttonSize = 40.0f;
	const float buttonSpacing = ImGui::GetStyle().ItemSpacing.x;
	const float buttonsWidth = buttonSize * 2.0f + buttonSpacing;

	Widgets::DrawLockButton(
		Selection::IsSelectionLocked(),
		[]()
		{
			if (Selection::IsSelectionLocked())
			{
				Selection::UnlockSelection();
			}
			else
			{
				Selection::LockSelection();
			}
		},
		"Selection");

	if (asset)
	{
		ImGui::SameLine();

		Widgets::DrawSaveButton(
			asset->IsDirty(),
			[this, asset]()
			{
				const bool saved = AssetRegistry::SaveAsset(asset);

				m_saveFailed = !saved;

				if (saved)
				{
					m_hasSavedChanges = true;
				}
			},
			m_saveFailed);
	}

	ImGui::SameLine();

	const float nameWidth = ImGui::GetContentRegionAvail().x - buttonsWidth - buttonSpacing;
	const std::string typeName = selected->GetTypeIndex().name();

	const auto& fonts = GetEditorFonts();
	ImGui::BeginGroup();
	ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + nameWidth);

	ImGui::PushFont(fonts.Bold);
	if (asset)
	{
		ImGui::TextUnformatted(selected->GetName().c_str());
	}
	else
	{
		Widgets::InputField("Name: ", selected->GetName(), [selected](const std::string& newName) { selected->SetName(newName); });
	}
	ImGui::PopFont();

	ImGui::TextDisabled("%s", typeName.c_str());
	ImGui::PopTextWrapPos();
	ImGui::EndGroup();

	if (asset)
	{
		ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - buttonsWidth);

		Widgets::ToolbarButtonOptions openFolderOptions;
		openFolderOptions.IconPath = Resources::Icons::Light::FolderOpen;
		openFolderOptions.Tooltip = "Open in File Explorer";
		openFolderOptions.IconSize = 24.0f;
		openFolderOptions.Size = ImVec2(buttonSize, buttonSize);
		openFolderOptions.ID = "OpenInExplorer";

		Widgets::ToolbarButton(openFolderOptions, [asset]() { Shell::OpenInFileExplorer(AssetRegistry::GetEntry(asset->GetGuid())->FilePath.string()); });

		ImGui::SameLine();

		Widgets::ToolbarButtonOptions openExternalOptions;
		openExternalOptions.IconPath = Resources::Icons::Light::ArrowTopRight;
		openExternalOptions.Tooltip = "Open asset";
		openExternalOptions.IconSize = 24.0f;
		openExternalOptions.Size = ImVec2(buttonSize, buttonSize);
		openExternalOptions.ID = "OpenAsset";

		Widgets::ToolbarButton(openExternalOptions, [asset]() { AssetBrowserPanel::SelectAsset(asset.get()); });
	}

	ImGui::Separator();
}

void Elevate::Editor::AnalyserPanel::RenderComponent(Component* comp)
{
	const TypeLayout layout = comp->GetLayout();

	EECategory category = comp->GetCategory();

	glm::vec4 color = category.GetCategoryColor() * 0.5f;

	ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(color.r + 0.3f, color.g + 0.3f, color.b + 0.3f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(color.r, color.g, color.b, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(color.r + 0.1f, color.g + 0.1f, color.b + 0.1f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(color.r + 0.2f, color.g + 0.2f, color.b + 0.2f, 1.0f));

	RenderComponentLayout(layout, comp);
}

void Elevate::Editor::AnalyserPanel::RenderComponentLayout(const TypeLayout& layout, Component* component)
{
	const void* texHandle = nullptr;
	if (component)
	{
		if (!m_textureCache.count(component))
		{
			m_textureCache.insert({component, component->GetEditorIconHandle()});
		}
		texHandle = m_textureCache.at(component);
	}

	if (Widgets::CollapsingHeader((layout.GetName()).c_str(), layout.GetFieldCount() > 0, texHandle,
			[&layout, &component]()
			{
				float menu_width = 0;

				if (component)
				{
					ImGuiStyle& style = ImGui::GetStyle();

					float customButtonWidth = 25.0f;
					float customButtonHeight = ImGui::GetFontSize() + style.FramePadding.y * 2.0f;
					menu_width = customButtonWidth + style.FramePadding.x;

					ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - customButtonWidth, ImGui::GetCursorPosY()));
					ImGui::PushID(layout.GetName().c_str());
					if (ImGui::Button("...", ImVec2(customButtonWidth, customButtonHeight)))
						ImGui::OpenPopup("HeaderMenu");

					ImGui::Dummy(ImVec2(0.0f, 0.0f));

					if (ImGui::BeginPopup("HeaderMenu"))
					{
						if (ImGui::MenuItem("Remove Component"))
						{
							EditorLayer::Get().PushCommand(std::make_unique<RemoveComponentCommand>(component));
						}
						ImGui::EndPopup();
					}
					ImGui::PopID();
				}

				return menu_width;
			}))
	{
		ImGui::PopStyleColor(4);

		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
		for (const TypeField& field : layout)
		{
			RenderField(field);
		}
		ImGui::PopStyleVar();
	}
	else
	{
		ImGui::PopStyleColor(4);
	}
}

bool Elevate::Editor::AnalyserPanel::RenderField(const TypeField& field)
{
	if (!field.data && field.type != EngineDataType::Custom)
	{
		ImGui::TextColored(ImVec4(1, 0, 0, 1), "[Null Data Pointer] %s", field.GetDisplayName().c_str());
		return false;
	}

	bool changed = false;

	ImGui::BeginDisabled(field.readOnly);
	ImGui::PushID(field.data);

	switch (field.type)
	{
	case EngineDataType::Int:
		changed = ImGui::InputInt(field.GetDisplayName().c_str(), (int*)(field.data));
		break;
	case EngineDataType::Int2:
		changed = ImGui::InputInt2(field.GetDisplayName().c_str(), (int*)(field.data));
		break;
	case EngineDataType::Int3:
		changed = ImGui::InputInt3(field.GetDisplayName().c_str(), (int*)(field.data));
		break;
	case EngineDataType::Int4:
		changed = ImGui::InputInt4(field.GetDisplayName().c_str(), (int*)(field.data));
		break;

	case EngineDataType::Float:
		changed = ImGui::InputFloat(field.GetDisplayName().c_str(), (float*)(field.data));
		break;
	case EngineDataType::Float2:
		changed = ImGui::InputFloat2(field.GetDisplayName().c_str(), (float*)(field.data));
		break;
	case EngineDataType::Float3:
		if (field.isColor)
		{
			constexpr ImGuiColorEditFlags colorFlags = ImGuiColorEditFlags_HDR;
			changed = ImGui::ColorEdit3(field.GetDisplayName().c_str(), (float*)(field.data), colorFlags);
		}
		else
		{
			changed = ImGui::InputFloat3(field.GetDisplayName().c_str(), (float*)(field.data));
		}
		break;
	case EngineDataType::Float4:
		if (field.isColor)
		{
			constexpr ImGuiColorEditFlags colorFlags = ImGuiColorEditFlags_HDR;
			changed = ImGui::ColorEdit4(field.GetDisplayName().c_str(), (float*)(field.data), colorFlags);
		}
		else
		{
			changed = ImGui::InputFloat4(field.GetDisplayName().c_str(), (float*)(field.data));
		}
		break;

	case EngineDataType::Bool:
		changed = ImGui::Checkbox(field.GetDisplayName().c_str(), (bool*)(field.data));
		break;

	case EngineDataType::String:
	{
		std::string* value = static_cast<std::string*>(const_cast<void*>(field.data));

		changed = ImGui::InputText(field.GetDisplayName().c_str(), value);
		break;
	}

	case EngineDataType::Enum:
	{
		const auto* enumInfo = TypeRegistry::GetEnum(field.GetTargetType());

		if (!enumInfo)
		{
			ImGui::TextColored(ImVec4(1, 0, 0, 1), "[Unknown Enum] %s", field.GetDisplayName().c_str());
			break;
		}

		const EnumType currentValue = *static_cast<const EnumType*>(field.data);
		const char* currentName = "Unknown";

		for (const auto& value : enumInfo->Values)
		{
			if (value.Value == currentValue)
			{
				currentName = value.Name.c_str();
				break;
			}
		}

		float totalWidth = ImGui::CalcItemWidth();
		ImGui::SetNextItemWidth(totalWidth);

		std::string inputID = "##" + field.name;

		if (ImGui::BeginCombo(inputID.c_str(), currentName))
		{
			for (const auto& value : enumInfo->Values)
			{
				const bool selected = value.Value == currentValue;

				if (ImGui::Selectable(value.Name.c_str(), selected))
				{
					*const_cast<EnumType*>(static_cast<const EnumType*>(field.data)) = value.Value;
					changed = true;
				}

				if (selected)
				{
					ImGui::SetItemDefaultFocus();
				}
			}

			ImGui::EndCombo();
		}

		ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
		ImGui::TextUnformatted(field.GetDisplayName().c_str());

		break;
	}
	case EngineDataType::Custom:
	{
		const void* customData = field.data;

		if (!customData)
		{
			ImGui::TextDisabled("%s: [None]", field.GetDisplayName().c_str());
			break;
		}

		if (!field.flatten)
		{
			if (ImGui::TreeNodeEx(
					field.GetDisplayName().c_str(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanFullWidth | ImGuiTreeNodeFlags_FramePadding))
			{
				for (const auto& child : field.children)
				{
					changed |= RenderField(child);
				}

				ImGui::TreePop();
			}
		}
		else
		{
			for (const auto& child : field.children)
			{
				RenderField(child);
			}
		}

		break;
	}
	case EngineDataType::GUID: // We do not display the guid
		break;

	case EngineDataType::ObjectPtr:
	{
		// Use the virtual interface only; do NOT cast to a concrete EEObjectPtr<T>
		// instantiation (field T may be GameObject/Asset/etc and layout differs).
		auto* objPtr = static_cast<IEEObjectPtr*>(const_cast<void*>(field.data));

		if (objPtr)
		{
			const Guid guid = objPtr->GetGuid();
			auto* assetEntry = AssetRegistry::GetEntry(guid);

			std::shared_ptr<EEObject> resolved = nullptr;
			if (guid.IsValid())
			{
				// Tries scene-object resolver first, then asset registry.
				resolved = Detail::ResolveSceneObjectHelper(guid);
			}

			std::string displayName = "None";
			if (guid.IsValid() || resolved)
			{
				if (assetEntry)
				{
					displayName = assetEntry->AssetName;
				}
				else if (resolved)
				{
					displayName = resolved->GetName();
				}
				else
				{
					displayName = "Missing Reference";
				}
			}

			const std::type_index targetType = field.GetTargetType();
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

			ImGui::PushID(field.name.c_str());

			const float rowHeight = ImGui::GetFrameHeight();
			const float iconBox = rowHeight - 2.0f;
			const float smallBtnSize = rowHeight;
			const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
			const float totalWidth = ImGui::CalcItemWidth();
			const float objectFieldWidth = std::max(80.0f, totalWidth - smallBtnSize * 2.0f - spacing * 2.0f);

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

			ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.16f, 0.17f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.20f, 0.22f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.24f, 0.24f, 0.26f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.10f, 0.10f, 0.10f, 1.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);

			const bool openPicker = ImGui::Button("##objfield", ImVec2(objectFieldWidth, rowHeight));
			const ImVec2 fieldMin = ImGui::GetItemRectMin();
			const ImVec2 fieldMax = ImGui::GetItemRectMax();
			auto* dl = ImGui::GetWindowDrawList();

			// Icon/preview (game objects use a generic object/circle marker, not the picker "adjust" icon)
			ImTextureID iconTex = (ImTextureID)noneIcon->GetNativeHandle();
			bool hasPreview = false;
			if (std::shared_ptr<Asset> resolvedAsset = std::dynamic_pointer_cast<Asset>(resolved))
			{
				auto previewSystem = Application::Get().GetServices().Resolve<AssetPreviewSystem>();
				if (previewSystem)
				{
					if (void* preview = previewSystem->GetPreview(resolvedAsset, 64))
					{
						iconTex = (ImTextureID)preview;
						hasPreview = true;
					}
				}
			}

			const float pad = 3.0f;
			const ImVec2 iconMin(fieldMin.x + pad, fieldMin.y + pad);
			const ImVec2 iconMax(fieldMin.x + pad + iconBox - pad * 2.0f, fieldMax.y - pad - 2.0f); // leave room for accent line
			if (hasPreview)
			{
				dl->AddImage(iconTex, iconMin, iconMax, ImVec2(0, 1), ImVec2(1, 0));
			}
			else if (isGameObjectTarget || resolved)
			{
				// Simple object icon (cube-ish dot) so it doesn't reuse the picker button icon.
				const ImVec2 c((iconMin.x + iconMax.x) * 0.5f, (iconMin.y + iconMax.y) * 0.5f);
				const float r = (iconMax.x - iconMin.x) * 0.28f;
				dl->AddCircleFilled(c, r, IM_COL32((int)(accent.r * 255), (int)(accent.g * 255), (int)(accent.b * 255), 255), 12);
				dl->AddCircle(c, r, IM_COL32(20, 20, 20, 220), 12, 1.0f);
			}
			else
			{
				dl->AddImage(iconTex, iconMin, iconMax, ImVec2(0, 1), ImVec2(1, 0));
			}

			// Colored type line at the very bottom (does not overlap text)
			dl->AddRectFilled(ImVec2(fieldMin.x + 2.0f, fieldMax.y - 2.0f), ImVec2(fieldMax.x - 2.0f, fieldMax.y),
				IM_COL32((int)(accent.r * 255), (int)(accent.g * 255), (int)(accent.b * 255), 230), 1.0f);

			// Label text (vertically centered above accent line)
			const std::string labelText = (guid.IsValid() || resolved) ? displayName : std::string("None (" + targetTypeName + ")");
			ImGuiStyle& style = ImGui::GetStyle();
			ImVec4 textCol = (guid.IsValid() || resolved) ? style.Colors[ImGuiCol_Text] : style.Colors[ImGuiCol_TextDisabled];
			if (!resolved && guid.IsValid())
				textCol = ImVec4(0.95f, 0.55f, 0.25f, 1.0f);
			const float textX = fieldMin.x + iconBox + 4.0f;
			const float textY = fieldMin.y + ((rowHeight - 2.0f) - ImGui::GetTextLineHeight()) * 0.5f;
			const std::string clippedLabel = elideText(labelText, (fieldMax.x - 6.0f) - textX);
			dl->AddText(ImVec2(textX, textY), ImGui::GetColorU32(textCol), clippedLabel.c_str());

			if (openPicker)
			{
				ImGui::OpenPopup("Select Object##ObjectPickerPopup");
			}

			// Drag-drop target on the field
			if (ImGui::BeginDragDropTarget())
			{
				bool delivered = false;
				const EditorPayload* payload = EditorDragDrop::AcceptPayload(0, &delivered);
				if (delivered && payload)
				{
					if (isGameObjectTarget && payload->HasGameObjects())
					{
						const Guid goGuid = payload->GameObjectGuids.front();
						std::shared_ptr<GameObject> resolvedGo = nullptr;
						for (Scene* scene : Scene::GetAliveScenes())
						{
							if (!scene)
								continue;
							resolvedGo = scene->FindObjectByGuid(goGuid);
							if (resolvedGo)
								break;
						}
						if (resolvedGo)
						{
							objPtr->SetObject(resolvedGo);
							changed = true;
						}
					}
					else if (!isGameObjectTarget && payload->HasAssets())
					{
						const Guid droppedGuid = payload->AssetGuids.front();
						if (droppedGuid.IsValid())
						{
							// Only assign if the asset type matches the field target (or if target isn't a known asset type match).
							auto* entry = AssetRegistry::GetEntry(droppedGuid);
							bool typeOk = (entry == nullptr); // unknown -> let resolver decide
							if (entry)
							{
								auto compatible = AssetRegistry::GetAssetsOfType(targetType);
								typeOk = std::find(compatible.begin(), compatible.end(), droppedGuid) != compatible.end();
							}

							if (typeOk)
							{
								objPtr->SetGuid(droppedGuid);
								changed = true;
							}
						}
					}
				}
				ImGui::EndDragDropTarget();
			}

			ImGui::PopStyleVar(); // FrameBorderSize
			ImGui::PopStyleColor(4);
			ImGui::PopStyleVar(2); // FramePadding, FrameRounding

			// Small picker button (compact, same row height)
			ImGui::SameLine(0, spacing);
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2.0f, 2.0f));
			const bool pickerPressed = ImGui::Button("##pickerbtn", ImVec2(smallBtnSize, rowHeight));
			const ImVec2 bMin = ImGui::GetItemRectMin();
			const ImVec2 bMax = ImGui::GetItemRectMax();
			// Draw a small circle-dot picker glyph (no oversized icon texture)
			const ImVec2 bc((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);
			const float br = (rowHeight * 0.22f);
			const ImU32 glyphCol = ImGui::GetColorU32(ImGuiCol_Text);
			dl->AddCircle(bc, br, glyphCol, 12, 1.4f);
			dl->AddCircleFilled(bc, br * 0.35f, glyphCol, 8);
			ImGui::PopStyleVar();
			if (pickerPressed)
			{
				ImGui::OpenPopup("Select Object##ObjectPickerPopup");
			}

			// Clear reference button (keeps the row compact, no extra "None" button inside the popup needed)
			ImGui::SameLine(0, spacing);
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2.0f, 2.0f));
			const bool hasReference = guid.IsValid() || resolved;
			ImGui::BeginDisabled(!hasReference);
			const bool clearPressed = ImGui::Button("##clearref", ImVec2(smallBtnSize, rowHeight));
			ImGui::EndDisabled();
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && hasReference)
			{
				ImGui::SetTooltip("Clear reference");
			}
			const ImVec2 cMin = ImGui::GetItemRectMin();
			const ImVec2 cMax = ImGui::GetItemRectMax();
			const ImU32 clearCol = ImGui::GetColorU32(hasReference ? ImGuiCol_Text : ImGuiCol_TextDisabled);
			const ImVec2 cc((cMin.x + cMax.x) * 0.5f, (cMin.y + cMax.y) * 0.5f);
			const float cr = rowHeight * 0.18f;
			dl->AddLine(ImVec2(cc.x - cr, cc.y - cr), ImVec2(cc.x + cr, cc.y + cr), clearCol, 1.4f);
			dl->AddLine(ImVec2(cc.x - cr, cc.y + cr), ImVec2(cc.x + cr, cc.y - cr), clearCol, 1.4f);
			ImGui::PopStyleVar();
			if (clearPressed)
			{
				objPtr->ResetObject();
				changed = true;
			}

			ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
			ImGui::TextUnformatted(field.GetDisplayName().c_str());

			// Picker popup (content-browser-like)
			const ImGuiViewport* vp = ImGui::GetMainViewport();
			const ImVec2 popupSize(480.0f, 400.0f);
			ImGui::SetNextWindowSize(popupSize, ImGuiCond_Appearing);
			ImGui::SetNextWindowPos(
				ImVec2(vp->WorkPos.x + (vp->WorkSize.x - popupSize.x) * 0.5f, vp->WorkPos.y + (vp->WorkSize.y - popupSize.y) * 0.5f), ImGuiCond_Appearing);
			bool pickerOpen = true;
			if (ImGui::BeginPopupModal("Select Object##ObjectPickerPopup", &pickerOpen, ImGuiWindowFlags_NoSavedSettings))
			{
				static char searchBuf[128] = {};
				static const void* searchOwner = nullptr;

				// Reset search when opening for a different field
				if (searchOwner != (const void*)objPtr)
				{
					searchOwner = (const void*)objPtr;
					searchBuf[0] = '\0';
				}

				ImGui::Text("%s", field.GetDisplayName().c_str());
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
				ImGui::BeginChild("##objpicker_list", ImVec2(0.0f, 0.0f), false, ImGuiWindowFlags_AlwaysVerticalScrollbar);

				const float tileSize = 64.0f;
				const float cellWidth = 96.0f;
				const float cellHeight = 104.0f;
				const float tileWidth = cellWidth - 6.0f;
				const float tileHeight = cellHeight - 6.0f;
				const float avail = ImGui::GetContentRegionAvail().x;
				const int columns = std::max(1, (int)(avail / cellWidth));
				int index = 0;

				auto drawTile =
					[&](const std::string& name, ImTextureID tex, bool hasTex, const glm::vec4& tileAccent, bool selected, const std::function<void()>& onClick)
				{
					ImGui::PushID(index++);

					const ImVec2 cursor = ImGui::GetCursorScreenPos();
					const ImVec2 tileMin = cursor;
					const ImVec2 tileMax = ImVec2(cursor.x + tileWidth, cursor.y + tileHeight);
					auto* listDl = ImGui::GetWindowDrawList();

					if (ImGui::InvisibleButton("##tile", ImVec2(tileWidth, tileHeight)))
					{
						onClick();
					}
					const bool hovered = ImGui::IsItemHovered();

					const ImU32 bg = selected ? IM_COL32(66, 88, 128, 255) : (hovered ? IM_COL32(54, 54, 58, 255) : IM_COL32(44, 44, 46, 255));
					listDl->AddRectFilled(tileMin, tileMax, bg, 4.0f);
					listDl->AddRect(tileMin, tileMax, selected ? IM_COL32(120, 160, 220, 255) : IM_COL32(26, 26, 28, 255), 4.0f);

					const ImVec2 imgMin(cursor.x + (tileWidth - tileSize) * 0.5f, cursor.y + 8.0f);
					const ImVec2 imgMax(imgMin.x + tileSize, imgMin.y + tileSize);
					if (hasTex && tex)
					{
						listDl->AddImage(tex, imgMin, imgMax, ImVec2(0, 1), ImVec2(1, 0));
					}
					else
					{
						const ImVec2 c((imgMin.x + imgMax.x) * 0.5f, (imgMin.y + imgMax.y) * 0.5f);
						listDl->AddCircleFilled(c, 14.0f, IM_COL32((int)(tileAccent.r * 255), (int)(tileAccent.g * 255), (int)(tileAccent.b * 255), 255), 16);
						listDl->AddCircle(c, 14.0f, IM_COL32(20, 20, 20, 220), 16, 1.2f);
					}

					// accent line at tile bottom
					listDl->AddRectFilled(ImVec2(tileMin.x + 4.0f, tileMax.y - 5.0f), ImVec2(tileMax.x - 4.0f, tileMax.y - 2.0f),
						IM_COL32((int)(tileAccent.r * 255), (int)(tileAccent.g * 255), (int)(tileAccent.b * 255), 255), 2.0f);

					const std::string elidedName = elideText(name, tileWidth - 8.0f);
					const float textW = ImGui::CalcTextSize(elidedName.c_str()).x;
					const float textX = cursor.x + std::max(4.0f, (tileWidth - textW) * 0.5f);
					const float textY = cursor.y + tileSize + 14.0f;
					listDl->AddText(ImVec2(textX, textY), ImGui::GetColorU32(ImGuiCol_Text), elidedName.c_str());

					if (hovered && elidedName != name)
					{
						ImGui::SetTooltip("%s", name.c_str());
					}

					ImGui::PopID();

					const int col = (index - 1) % columns;
					if (col != columns - 1)
						ImGui::SameLine();
				};

				bool hasOptions = false;

				// Assets
				for (auto& assetGuid : AssetRegistry::GetAssetsOfType(targetType))
				{
					auto* entry = AssetRegistry::GetEntry(assetGuid);
					if (!entry || !matchesSearch(entry->AssetName))
						continue;

					hasOptions = true;
					glm::vec4 tileAccent = accentForExt(entry->FilePath.extension().string());

					ImTextureID tex = (ImTextureID)0;
					bool hasTex = false;
					auto previewSystem = Application::Get().GetServices().Resolve<AssetPreviewSystem>();
					if (previewSystem)
					{
						if (void* preview = previewSystem->GetPreview(assetGuid, 64))
						{
							tex = (ImTextureID)preview;
							hasTex = true;
						}
					}

					const bool selected = (guid == assetGuid);
					drawTile(entry->AssetName, tex, hasTex, tileAccent, selected,
						[&]()
						{
							objPtr->SetGuid(assetGuid);
							changed = true;
							ImGui::CloseCurrentPopup();
						});
				}

				// Scene GameObjects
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
									drawTile(name, (ImTextureID)0, false, glm::vec4(0.35f, 0.75f, 0.45f, 1.0f), selected,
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
				{
					ImGui::TextDisabled("No compatible objects found.");
				}

				ImGui::EndChild();
				ImGui::EndPopup();
			}

			ImGui::PopID();
		}
		else
		{
			ImGui::TextColored(ImVec4(1, 0, 0, 1), "[Null Data EEObjectPtr] %s", field.GetDisplayName().c_str());
		}
		break;
	}

	default:
		ImGui::TextColored(ImVec4(1, 0, 0, 1), "Unsupported data type: %s", field.name.c_str());
		break;
	}

	ImGui::PopID();

	ImGui::EndDisabled();

	if (!field.tooltip.empty())
	{
		ImGui::SetItemTooltip("%s", field.tooltip.c_str());
	}

	if (changed)
	{
		field.NotifyChanged();
	}

	return changed;
}

void Elevate::Editor::AnalyserPanel::InsertCategory(CategoryMenu& root, const TypeRegistry::Entry& entry)
{
	auto* compTrait = entry.GetTrait<ComponentTypeTrait>();
	auto* editorTrait = entry.GetTrait<EditorTypeTrait>();

	if (!editorTrait || !editorTrait->visible || !compTrait)
	{
		return;
	}

	std::string path = compTrait->category.GetPath();

	if (path.empty())
	{
		root.items.push_back(&entry);
		return;
	}

	CategoryMenu* current = &root;
	size_t start = 0;

	while (start < path.size())
	{
		size_t pos = path.find('/', start);
		std::string part;

		if (pos == std::string::npos)
		{
			part = path.substr(start);
			start = path.size();
		}
		else
		{
			part = path.substr(start, pos - start);
			start = pos + 1;
		}

		if (part.empty())
		{
			continue;
		}

		bool found = false;
		size_t index = 0;
		for (size_t i = 0; i < current->childs.size(); ++i)
		{
			if (current->childs[i].category.GetName() == part)
			{
				index = i;
				found = true;
				break;
			}
		}

		if (!found)
		{
			CategoryMenu child;
			child.category = EECategory(part);
			current->childs.push_back(std::move(child));
			index = current->childs.size() - 1;
		}

		current = &current->childs[index];

		if (start >= path.size() || pos == std::string::npos)
		{
			current->items.push_back(&entry);
			break;
		}
	}
}

void Elevate::Editor::AnalyserPanel::DrawCategoryChildren(const CategoryMenu& category, std::weak_ptr<GameObject> obj)
{
	// Grey out the item if it is already added to the current GameObject
	for (auto& entry : category.items)
	{
		auto* compTrait = entry->GetTrait<ComponentTypeTrait>();
		bool alreadyAdded = false;
		for (auto& type : m_alredyAddedComponents)
		{
			if (type == entry->type)
			{
				alreadyAdded = true;
				break;
			}
		}

		ImGui::BeginDisabled(alreadyAdded);
		if (ImGui::Selectable(entry->name.c_str()))
		{
			if (auto go = obj.lock())
			{
				EditorLayer::Get().PushCommand(std::make_unique<AddComponentCommand>(go, compTrait->factory, compTrait->destructor));
			}
		}
		ImGui::EndDisabled();
	}
}

void Elevate::Editor::AnalyserPanel::DrawCategoryMenu(const CategoryMenu& menu, std::weak_ptr<GameObject> obj)
{
	if (!menu.category.GetName().empty())
	{
		if (ImGui::BeginMenu(menu.category.GetName().c_str()))
		{
			for (auto& child : menu.childs)
			{
				DrawCategoryMenu(child, obj);
			}

			DrawCategoryChildren(menu, obj);

			ImGui::EndMenu();
		}
	}
	else
	{
		for (auto& child : menu.childs)
		{
			DrawCategoryMenu(child, obj);
		}
	}
}

#endif // EE_EDITOR_BUILD