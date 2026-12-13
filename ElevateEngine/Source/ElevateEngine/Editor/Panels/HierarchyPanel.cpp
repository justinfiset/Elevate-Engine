module;

#include <cstdint>
#include <memory>
#include <string>

#include "imgui.h"

module Elevate.Editor.Panels.HierarchyPanel;

#ifdef EE_EDITOR_BUILD

// Core
import Elevate.Core.Application;
import Elevate.Core.Scene;
import Elevate.Core.Objects.ObjectPtr;
// Editor
import Elevate.Editor.Selection;
import Elevate.Editor.Resources;
import Elevate.Editor.Layer;
import Elevate.Editor.Widgets.ContextMenu;
import Elevate.Editor.DragDrop;

namespace Elevate::Editor
{
	static std::shared_ptr<GameObject> ResolveDraggedGameObject(const EditorPayload& payload, Scene* scene)
	{
		if (payload.GameObjectGuids.empty() || !scene)
			return nullptr;
		return scene->FindObjectByGuid(payload.GameObjectGuids.front());
	}

	static void HandleSceneDragDrop(const EEObjectPtr<Scene>& scene)
	{
		if (ImGui::BeginDragDropTarget())
		{
			bool delivered = false;
			const EditorPayload* payload = EditorDragDrop::AcceptPayload(0, &delivered);
			if (delivered && payload && payload->HasGameObjects())
			{
				if (auto draggedObject = ResolveDraggedGameObject(*payload, scene.get()))
				{
					draggedObject->SetParent({});
				}
			}

			ImGui::EndDragDropTarget();
		}
	}

	static void HandleHierarchyDragDrop(const EEObjectPtr<GameObject>& object)
	{
		// Drag source
		if (ImGui::BeginDragDropSource())
		{
			EditorDragDrop::BeginPayload(EditorDragDrop::MakeGameObjectPayload(object->GetGuid()));
			ImGui::Text("%s", object->GetName().c_str());
			ImGui::EndDragDropSource();
		}

		// Drop target
		if (ImGui::BeginDragDropTarget())
		{
			bool delivered = false;
			const EditorPayload* payload = EditorDragDrop::AcceptPayload(0, &delivered);
			if (delivered && payload && payload->HasGameObjects())
			{
				auto* scene = object ? object->GetScene() : nullptr;
				if (auto draggedObject = ResolveDraggedGameObject(*payload, scene))
				{
					if (draggedObject.get() != object.get())
					{
						draggedObject->SetParent(object.ToWeak());
					}
				}
			}

			ImGui::EndDragDropTarget();
		}
	}

	void HierarchyPanel::DrawTreeHierarchy(EEObjectPtr<GameObject> object)
	{
		ImGuiTreeNodeFlags nodeFlags =
			ImGuiTreeNodeFlags_FramePadding | ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow;

		if (!object->HasChild())
		{
			nodeFlags |= ImGuiTreeNodeFlags_Leaf;
		}

		if (object.get() == Selection::GetSelectedObject().lock().get())
		{
			nodeFlags |= ImGuiTreeNodeFlags_Selected;
		}

		bool open = false;
		if (m_renaming && object == m_renamedObject)
		{
			ImGui::Image((ImTextureID)m_objectTexture->GetNativeHandle(), ImVec2(16, 16));
			ImGui::SameLine();

			ImGui::PushID(object.get());

			open = ImGui::TreeNodeEx(("##" + std::to_string((uintptr_t)object.get())).c_str(), nodeFlags);

			ImGui::SameLine();

			ImGui::SetKeyboardFocusHere();

			ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x);
			if (ImGui::InputText("##Rename", m_renameBuffer, sizeof(m_renameBuffer), ImGuiInputTextFlags_EnterReturnsTrue))
			{
				EndRename(object);
			}

			// Stop renaming if click is detected outside of rename box
			if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right))
			{
				ImVec2 min = ImGui::GetItemRectMin();
				ImVec2 max = ImGui::GetItemRectMax();
				ImVec2 mousePos = ImGui::GetMousePos();

				bool isMouseOutsideInput = mousePos.x < min.x || mousePos.x > max.x || mousePos.y < min.y || mousePos.y > max.y;

				if (isMouseOutsideInput)
				{
					EndRename(object);
				}
			}

			ImGui::PopID();
		}
		else
		{
			ImGui::Image((ImTextureID)m_objectTexture->GetNativeHandle(), ImVec2(16, 16));
			ImGui::SameLine();

			open = ImGui::TreeNodeEx((object->GetName() + "##" + std::to_string((uintptr_t)object.get())).c_str(), nodeFlags);
			HandleHierarchyDragDrop(object);

			if (Widgets::ContextMenu::BeginOnItem("HierarchyPanelContextMenu"))
			{
				if (ImGui::MenuItem("Delete"))
				{
					if (Selection::GetSelectedObject().lock().get() == object.get())
					{
						Selection::SelectObject(nullptr);
					}
					object->Destroy();
				}
				if (ImGui::MenuItem("Rename"))
				{
					m_renaming = true;
					m_renamedObject = object;
					std::strncpy(m_renameBuffer, object->GetName().c_str(), sizeof(m_renameBuffer) - 1);
					m_renameBuffer[sizeof(m_renameBuffer) - 1] = '\0';
				}

				Widgets::ContextMenu::End();
			}
		}

		if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
		{
			Selection::SelectObject(object);
		}

		if (open)
		{
			for (const auto& child : object->GetChilds())
			{
				DrawTreeHierarchy(child);
			}
			ImGui::TreePop();
		}
	}

	void HierarchyPanel::EndRename(const EEObjectPtr<GameObject>& object)
	{
		object->SetName(m_renameBuffer);
		m_renaming = false;
		m_renamedObject = nullptr;
	}

	HierarchyPanel::HierarchyPanel()
	{
		const TextureMetadata iconMeta = TextureMetadataBuilder::UIIcon(48);
		m_sceneTexture = Texture::CreateFromFile(Resources::Icons::Light::Scene, iconMeta);
		m_objectTexture = Texture::CreateFromFile(Resources::Icons::Light::Object, iconMeta);
	}

	void HierarchyPanel::OnImGuiRender()
	{
		EditorPanel::OnImGuiRender();

		ImGui::Begin("Hierarchy");

		// todo retreive with dependency injection in the future
		auto sceneManager = Application::Get().GetServices().Resolve<SceneManager>();
		for (auto it = sceneManager->begin(); it != sceneManager->end(); it++)
		{
			auto scene = *it;
			if (scene->GetType() == SceneType::RuntimeScene && !scene->GetRootObjects().empty())
			{
				ImGui::Image((ImTextureID)m_sceneTexture->GetNativeHandle(), ImVec2(16, 16));
				ImGui::SameLine();

				bool sceneOpen =
					ImGui::TreeNodeEx(scene->GetName().c_str(), ImGuiTreeNodeFlags_Framed | ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth);

				HandleSceneDragDrop(scene);

				if (sceneOpen)
				{
					for (const auto& object : scene->GetRootObjects())
					{
						DrawTreeHierarchy(object);
					}

					ImGui::InvisibleButton("##RootDropTarget", ImVec2(-1.0f, 8.0f));

					if (ImGui::BeginDragDropTarget())
					{
						bool delivered = false;
						const EditorPayload* payload = EditorDragDrop::AcceptPayload(0, &delivered);
						if (delivered && payload && payload->HasGameObjects())
						{
							if (auto draggedObject = ResolveDraggedGameObject(*payload, scene.get()))
							{
								draggedObject->SetParent({});
							}
						}

						ImGui::EndDragDropTarget();
					}

					ImGui::TreePop();
				}
			}
		}

		if (ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered())
		{
			if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			{
				Selection::SelectObject(nullptr);
			}
		}
		ImGui::End();
	}
}

#endif // EE_EDITOR_BUILD