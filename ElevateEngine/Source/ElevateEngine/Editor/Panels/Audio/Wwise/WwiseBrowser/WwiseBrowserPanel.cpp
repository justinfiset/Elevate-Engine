module;

#include <algorithm>
#include <cctype>
#include <memory>
#include <string>
#include <glm/vec4.hpp>
#include "imgui.h"
#include <ElevateEngine/Audio/Wwise/WwiseItem.h>
#ifdef EE_USES_WWISE
#include <ElevateEngine/Audio/Wwise/DataSources/WwiseMergedDataSource.h>
#endif

module Elevate.Editor.Panels.Audio.WwiseBrowser;

#ifdef EE_EDITOR_BUILD

// Audio
import Elevate.Audio.Wwise.SoundEngine;
import Elevate.Audio.Wwise.AssetSync;
import Elevate.Audio.Wwise.WwiseEventAsset;
import Elevate.Audio.Wwise.WwiseSoundBankAsset;
import Elevate.Audio.Wwise.WAAPI.Client;
import Elevate.Audio.SoundEngine;
import Elevate.Editor.DragDrop;
import Elevate.Editor.Message;
import Elevate.Editor.Selection;

#ifdef EE_USES_WWISE

namespace Elevate::Editor
{
	void WwiseBrowserPanel::OnImGuiRender()
	{
		EditorPanel::OnImGuiRender();

		// todo : prevent from being fetched each frame and only update when there is a refresh.
		Audio::Wwise::WwiseSoundEngine* wwiseEngine = Audio::Wwise::WwiseSoundEngine::Get();
		if (!wwiseEngine) // Protection in case the SoundEngine is misssconfigured
		{
			return;
		}

		const double now = ImGui::GetTime();
		if (m_lastSyncCheckTime < 0.0 || now - m_lastSyncCheckTime >= 1.0)
		{
			m_lastSyncCheckTime = now;
			auto mergedSource = std::dynamic_pointer_cast<WwiseMergedDataSource>(wwiseEngine->GetDataSource());
			const WwiseItemPtr mergedRoot = mergedSource ? mergedSource->GetItems().lock() : nullptr;
			const WwiseItemPtr dbRoot = mergedSource ? mergedSource->GetProjectDBItems().lock() : nullptr;
			m_needsSync = WwiseAssetSync::NeedsSync(mergedRoot, dbRoot);
		}

		if (m_needsSync)
		{
			ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.95f, 0.65f, 0.15f, 1.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
		}

		ImGui::Begin("Wwise Browser");

		if (m_needsSync)
		{
			ImGui::PopStyleVar();
			ImGui::PopStyleColor();
		}

		ImGui::BeginGroup();
		ImGui::Text(WAAPIClient::IsConnected() ? "Conntected to WAAPI." : "Not Connected to WAAPI");
		ImGui::EndGroup();

		ImGui::BeginGroup();
		if (ImGui::Button("Expand All"))
		{
			m_pendingExpandAction = ExpandAction::ExpandAll;
		}
		ImGui::SameLine();
		if (ImGui::Button("Collapse All"))
		{
			m_pendingExpandAction = ExpandAction::CollapseAll;
		}
		ImGui::SameLine();
		ImGui::InputTextWithHint("##WwiseSearch", "Search...", m_searchBuffer, sizeof(m_searchBuffer));
		ImGui::SameLine();
		if (ImGui::Button("Refresh"))
		{
			wwiseEngine->SyncSoundBankAssets(true);
			m_selectedItems.clear();
			m_lastSyncCheckTime = -1.0;
		}
		ImGui::SameLine();
		if (m_needsSync)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.52f, 0.12f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.95f, 0.62f, 0.20f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.75f, 0.44f, 0.10f, 1.0f));
		}
		if (ImGui::Button("Sync Assets"))
		{
			wwiseEngine->SyncSoundBankAssets(false);
			m_lastSyncCheckTime = -1.0;
		}
		if (m_needsSync)
		{
			ImGui::PopStyleColor(3);
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Wwise SoundBanks or Events have un-synced changes. Click to sync assets.");
			}
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
		if (ImGui::Button("Generate SoundBanks"))
		{
		}
		ImGui::EndGroup();
		ImGui::Separator();
		if (ImGui::BeginTable("WwiseBrowserTreeView", 3, ImGuiTableFlags_Resizable))
		{
			ImGui::TableSetupColumn("Wwise Item");
			ImGui::TableSetupColumn("State on Disk");
			ImGui::TableSetupColumn("State in SoundBanks");
			ImGui::TableHeadersRow();

			if (auto dataSource = wwiseEngine->GetDataSource())
			{
				DrawTreeView(dataSource->GetItems().lock());
			}

			ImGui::EndTable();
		}
		m_pendingExpandAction = ExpandAction::None;

		ImGui::End();
	}

	void WwiseBrowserPanel::DrawTreeView(WwiseItemPtr root)
	{
		if (!root)
		{
			return;
		}

		for (const auto& child : root->Children)
		{
			DrawItemsRecursive(child);
		}
	}

	bool WwiseBrowserPanel::MatchesFilterOrHasMatchingDescendant(const WwiseItemPtr& item, const std::string& lowerQuery) const
	{
		if (!item)
		{
			return false;
		}
		if (lowerQuery.empty())
		{
			return true;
		}

		std::string lowerName = item->Name;
		std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		if (lowerName.find(lowerQuery) != std::string::npos)
		{
			return true;
		}

		for (const auto& child : item->Children)
		{
			if (MatchesFilterOrHasMatchingDescendant(child, lowerQuery))
			{
				return true;
			}
		}
		return false;
	}

	void WwiseBrowserPanel::DrawItemsRecursive(WwiseItemPtr item)
	{
		if (!item)
		{
			return;
		}

		std::string lowerQuery = m_searchBuffer;
		std::transform(lowerQuery.begin(), lowerQuery.end(), lowerQuery.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		if (!MatchesFilterOrHasMatchingDescendant(item, lowerQuery))
		{
			return;
		}

		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);

		ImGuiTreeNodeFlags nodeFlags = ImGuiTreeNodeFlags_FramePadding | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow;
		if (!item->HasChildren())
		{
			nodeFlags |= ImGuiTreeNodeFlags_Leaf;
		}

		if (m_selectedItems.contains(item))
		{
			nodeFlags |= ImGuiTreeNodeFlags_Selected;
		}

		if (m_pendingExpandAction == ExpandAction::ExpandAll)
		{
			ImGui::SetNextItemOpen(true, ImGuiCond_Always);
		}
		else if (m_pendingExpandAction == ExpandAction::CollapseAll)
		{
			ImGui::SetNextItemOpen(false, ImGuiCond_Always);
		}
		else if (!lowerQuery.empty() && item->HasChildren())
		{
			ImGui::SetNextItemOpen(true, ImGuiCond_Always);
		}

		bool open = false;
		// todo impl.
		// ImGui::Image((ImTextureID)m_objectTexture->GetNativeHandle(), ImVec2(16, 16));
		// ImGui::SameLine();
		open = ImGui::TreeNodeEx((item->Name + "##" + item->GUID).c_str(), nodeFlags);

		if (item->IsEvent() && ImGui::BeginDragDropSource())
		{
			if (auto asset = WwiseAssetSync::EnsureEventAsset(item))
			{
				EditorDragDrop::BeginPayload(EditorDragDrop::MakeAssetPayload(asset->GetGuid()));
			}
			ImGui::Text("%s", item->Name.c_str());
			ImGui::EndDragDropSource();
		}
		else if (item->Type == WwiseType::SoundBank && ImGui::BeginDragDropSource())
		{
			if (auto asset = WwiseAssetSync::EnsureSoundBankAsset(item))
			{
				EditorDragDrop::BeginPayload(EditorDragDrop::MakeAssetPayload(asset->GetGuid()));
			}
			ImGui::Text("%s", item->Name.c_str());
			ImGui::EndDragDropSource();
		}

		if (ImGui::BeginPopupContextItem())
		{
			if (item->IsEvent())
			{
				ImGui::SeparatorText("Playback");
				ImGui::BeginDisabled(item->ShortID == 0);
				if (ImGui::MenuItem("Play Event"))
				{
					SoundEngine::PostEvent(item->ShortID);
				}
				ImGui::EndDisabled();

				ImGui::SeparatorText("Asset");
				if (ImGui::MenuItem("Create / Select Asset"))
				{
					if (auto asset = WwiseAssetSync::EnsureEventAsset(item))
					{
						Selection::SelectObject(asset);
					}
				}
			}
			else if (item->Type == WwiseType::SoundBank)
			{
				ImGui::SeparatorText("SoundBank");
				if (ImGui::MenuItem("Load SoundBank"))
				{
					if (Audio::Wwise::WwiseSoundEngine* wwiseEngine = Audio::Wwise::WwiseSoundEngine::Get())
					{
						wwiseEngine->LoadBank(item->Name + ".bnk");
					}
				}
				if (ImGui::MenuItem("Create / Select Asset"))
				{
					if (auto asset = WwiseAssetSync::EnsureSoundBankAsset(item))
					{
						Selection::SelectObject(asset);
					}
				}
			}
			ImGui::EndPopup();
		}

		if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
		{
			if (!ImGui::IsKeyDown(ImGuiKey::ImGuiKey_LeftCtrl))
			{
				m_selectedItems.clear();
			}
			m_selectedItems.insert(item);
		}

		if (open)
		{
			for (const auto& child : item->Children)
			{
				DrawItemsRecursive(child);
			}
			ImGui::TreePop();
		}

		// We do not draw in the other columns if the item is a parent
		if (!item->IsDirectory())
		{
			ImGui::TableSetColumnIndex(1);
			EditorMessage msg = GetDiskStatusText(item);
			glm::vec4 color = msg.GetColor();
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(color.r, color.g, color.b, color.a));
			ImGui::Text("%s", msg.message.c_str());
			ImGui::PopStyleColor();

			ImGui::TableSetColumnIndex(2);
			msg = GetSoundBanksStatusText(item);
			color = msg.GetColor();
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(color.r, color.g, color.b, color.a));
			ImGui::Text("%s", msg.message.c_str());
			ImGui::PopStyleColor();
		}
	}

	EditorMessage WwiseBrowserPanel::GetDiskStatusText(WwiseItemPtr item)
	{
		if (item->IsOnDisk)
		{
			return EditorMessage("On Disk", EditorMessage::Type::Message);
		}
		else
		{
			return EditorMessage("Not on Disk", EditorMessage::Type::Warning);
		}
	}

	EditorMessage WwiseBrowserPanel::GetSoundBanksStatusText(WwiseItemPtr item)
	{
		if (item->IsInBank)
		{
			return EditorMessage("SoundBank up to date", EditorMessage::Type::Message);
		}
		else
		{
			return EditorMessage("Missing in SoundBank", EditorMessage::Type::Warning);
		}
	}
}

#endif
#endif