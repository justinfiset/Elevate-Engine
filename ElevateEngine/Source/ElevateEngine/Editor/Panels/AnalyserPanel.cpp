module;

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

			std::string displayName = "[None (EEObject)]";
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
					displayName = "[Missing Reference]";
				}
			}

			char buf[128];
			strncpy(buf, displayName.c_str(), sizeof(buf) - 1);
			buf[sizeof(buf) - 1] = '\0';

			float buttonSize = ImGui::GetFontSize();
			float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
			float totalWidth = ImGui::CalcItemWidth();

			ImGui::SetNextItemWidth(totalWidth - buttonSize - spacing);
			ImGuiStyle& style = ImGui::GetStyle();

			ImVec4 textDisabled = style.Colors[ImGuiCol_TextDisabled];
			ImVec4 frameBgDisabled = style.Colors[ImGuiCol_FrameBg];
			frameBgDisabled.w *= style.DisabledAlpha;

			ImGui::PushStyleColor(ImGuiCol_FrameBg, frameBgDisabled);
			ImGui::PushStyleColor(ImGuiCol_Text, textDisabled);

			std::string inputID = "##" + field.name;
			ImGui::InputText(inputID.c_str(), buf, sizeof(buf), ImGuiInputTextFlags_ReadOnly);

			if (ImGui::BeginDragDropTarget())
			{
				if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("GAMEOBJECT_HIERARCHY"))
				{
					if (payload->IsDelivery() && field.GetTargetType() == typeid(GameObject))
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

			ImGui::PopStyleColor(2);

			ImGui::SameLine(0, spacing);
			if (ImGui::ImageButton("##picker", (ImTextureID)pickerIcon->GetNativeHandle(), ImVec2(buttonSize, buttonSize)))
			{
				ImGui::OpenPopup("AssetPickerPopup");
			}

			ImGui::SameLine(0, ImGui::GetStyle().ItemSpacing.x);

			std::shared_ptr<Asset> resolvedAsset = std::dynamic_pointer_cast<Asset>(resolved);
			const bool isAssetRef = (assetEntry != nullptr) || (resolvedAsset != nullptr);
			if (isAssetRef)
			{
				ImGui::BeginDisabled(!assetEntry || !assetEntry->isOnDisk);
				if (ImGui::ImageButton("##navigateto", (ImTextureID)navigateToIcon->GetNativeHandle(), ImVec2(buttonSize, buttonSize)))
				{
					if (resolvedAsset)
					{
						AssetBrowserPanel::SelectAsset(resolvedAsset.get());
					}
				}
				ImGui::EndDisabled();
				ImGui::SameLine(0, ImGui::GetStyle().ItemSpacing.x);
			}
			ImGui::TextUnformatted(field.GetDisplayName().c_str());

			if (ImGui::BeginPopup("AssetPickerPopup"))
			{
				ImGui::TextDisabled("Select %s", field.GetDisplayName().c_str());
				ImGui::Separator();

				if (ImGui::Selectable("##"))
				{
					objPtr->ResetObject();
					changed = true;
				}

				ImGui::SameLine(ImGui::GetStyle().ItemSpacing.x);
				ImGui::Image((ImTextureID)noneIcon->GetNativeHandle(), ImVec2(buttonSize, buttonSize));
				ImGui::SameLine();
				ImGui::Text("None");

				const std::type_index targetType = field.GetTargetType();
				const bool isGameObjectTarget = targetType == typeid(GameObject);
				bool hasOptions = false;

				for (auto& assetGuid : AssetRegistry::GetAssetsOfType(targetType))
				{
					auto* entry = AssetRegistry::GetEntry(assetGuid);
					if (!entry)
					{
						continue;
					}

					hasOptions = true;
					if (ImGui::Selectable(entry->AssetName.c_str()))
					{
						objPtr->SetGuid(assetGuid);
						changed = true;
					}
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
							{
								continue;
							}

							for (const auto& root : scene->GetRootObjects())
							{
								std::vector<EEObjectPtr<GameObject>> stack;
								stack.push_back(root);

								while (!stack.empty())
								{
									EEObjectPtr<GameObject> current = stack.back();
									stack.pop_back();
									if (!current)
									{
										continue;
									}

									hasOptions = true;
									const bool isSelected = guid == current->GetGuid();
									if (ImGui::Selectable(current->GetName().c_str(), isSelected))
									{
										objPtr->SetObject(current.ToShared());
										changed = true;
									}
									if (isSelected)
									{
										ImGui::SetItemDefaultFocus();
									}

									for (const auto& child : current->GetChilds())
									{
										stack.push_back(child);
									}
								}
							}
						}
					}
				}

				if (!hasOptions)
				{
					ImGui::TextDisabled("No compatible objects in this scene.");
				}

				ImGui::EndPopup();
			}

			if (field.GetTargetType() == typeid(GameObject))
			{
				auto resolvedGameObject = std::dynamic_pointer_cast<GameObject>(resolved);
				if (resolvedGameObject)
				{
					ImGui::SameLine();
					if (ImGui::SmallButton((std::string("Select##") + field.name).c_str()))
					{
						Selection::SelectObject(resolvedGameObject);
					}
				}
			}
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