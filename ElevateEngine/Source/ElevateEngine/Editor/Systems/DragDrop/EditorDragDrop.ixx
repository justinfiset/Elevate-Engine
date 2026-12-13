module;

#include <imgui.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

export module Elevate.Editor.DragDrop;

import Elevate.Foundations.Guid;

export namespace Elevate::Editor
{
	enum class EditorPayloadType : std::uint8_t
	{
		None = 0,
		AssetGuids,	 // Asset GUIDs (ObjectPtr/asset refs)
		FilePaths,	 // Filesystem paths (content browser move/copy/open)
		GameObjects, // Scene GameObject GUIDs
		Mixed,		 // Both assets and file paths present (e.g. content browser selection)
		Count
	};

	struct EditorPayload
	{
		EditorPayloadType Type = EditorPayloadType::None;

		// Asset refs
		std::vector<Guid> AssetGuids;

		// Filesystem paths (absolute)
		std::vector<std::string> FilePaths;

		// Scene object refs
		std::vector<Guid> GameObjectGuids;

		std::uint32_t GetCount() const
		{
			const size_t n = AssetGuids.size() + FilePaths.size() + GameObjectGuids.size();
			return static_cast<std::uint32_t>(n);
		}

		bool IsEmpty() const
		{
			return GetCount() == 0;
		}
		bool HasAssets() const
		{
			return !AssetGuids.empty();
		}
		bool HasFilePaths() const
		{
			return !FilePaths.empty();
		}
		bool HasGameObjects() const
		{
			return !GameObjectGuids.empty();
		}
	};

	// Single ImGui drag-drop payload type. ImGui only supports one active payload,
	// so we store the rich payload here and pass a tiny token through ImGui.
	inline constexpr const char* kEditorPayloadId = "EE_EDITOR_PAYLOAD";

	namespace EditorDragDrop
	{
		inline EditorPayload& MutablePayload()
		{
			static EditorPayload s_payload;
			return s_payload;
		}

		inline const EditorPayload& GetPayload()
		{
			return MutablePayload();
		}

		inline void SetPayload(EditorPayload payload)
		{
			MutablePayload() = std::move(payload);
		}

		inline void ClearPayload()
		{
			MutablePayload() = {};
		}

		inline EditorPayload MakeAssetPayload(std::vector<Guid> guids)
		{
			EditorPayload p;
			p.Type = EditorPayloadType::AssetGuids;
			p.AssetGuids = std::move(guids);
			return p;
		}

		inline EditorPayload MakeAssetPayload(const Guid& guid)
		{
			EditorPayload p;
			p.Type = EditorPayloadType::AssetGuids;
			if (guid.IsValid())
				p.AssetGuids.push_back(guid);
			return p;
		}

		inline EditorPayload MakeFilePathPayload(std::vector<std::string> paths)
		{
			EditorPayload p;
			p.Type = EditorPayloadType::FilePaths;
			p.FilePaths = std::move(paths);
			return p;
		}

		inline EditorPayload MakeGameObjectPayload(std::vector<Guid> guids)
		{
			EditorPayload p;
			p.Type = EditorPayloadType::GameObjects;
			p.GameObjectGuids = std::move(guids);
			return p;
		}

		inline EditorPayload MakeGameObjectPayload(const Guid& guid)
		{
			EditorPayload p;
			p.Type = EditorPayloadType::GameObjects;
			if (guid.IsValid())
				p.GameObjectGuids.push_back(guid);
			return p;
		}

		inline EditorPayload MakeContentBrowserPayload(std::vector<std::string> paths, std::vector<Guid> assetGuids)
		{
			EditorPayload p;
			p.FilePaths = std::move(paths);
			p.AssetGuids = std::move(assetGuids);
			if (p.HasAssets() && p.HasFilePaths())
				p.Type = EditorPayloadType::Mixed;
			else if (p.HasAssets())
				p.Type = EditorPayloadType::AssetGuids;
			else if (p.HasFilePaths())
				p.Type = EditorPayloadType::FilePaths;
			else
				p.Type = EditorPayloadType::None;
			return p;
		}

		// Call from within an ImGui drag source.
		inline void BeginPayload(const EditorPayload& payload)
		{
			MutablePayload() = payload;
			// ImGui needs a payload ID; actual data lives in MutablePayload().
			static const std::uint8_t s_token = 1;
			ImGui::SetDragDropPayload(kEditorPayloadId, &s_token, sizeof(s_token));
		}

		// Returns payload when accepted by ImGui (hover or delivery). Check outDelivery before consuming.
		inline const EditorPayload* AcceptPayload(ImGuiDragDropFlags flags = 0, bool* outDelivery = nullptr)
		{
			if (outDelivery)
				*outDelivery = false;
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kEditorPayloadId, flags))
			{
				if (outDelivery)
					*outDelivery = payload->IsDelivery();
				return &GetPayload();
			}
			return nullptr;
		}

		inline const EditorPayload* PeekPayload()
		{
			const ImGuiPayload* payload = ImGui::GetDragDropPayload();
			if (payload && payload->IsDataType(kEditorPayloadId))
			{
				return &GetPayload();
			}
			return nullptr;
		}
	}
}
