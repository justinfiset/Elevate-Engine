module;

#include <string>
#include <vector>
#include <cstdint>

export module Elevate.Editor.EditorDragDrop;

import Elevate.Foundatoins.Guid;

export namespace Elevate::Editor
{
	enum class EditorPayloadType : std::uint8_t
	{
		None,
		Asset,
		File,
		Folder,
		GameObject,
		
		Count
	};

	struct EditorPayload
	{
		EditorPayloadType Type = EditorPayloadType::None;

		std::vector<Guid> Guids;
		std::vector<std::string> Paths;

		std::uint32_t GetCount() const
		{
			switch (Type)
			{
			case EditorPayloadType::Asset:
			case EditorPayloadType::GameObject:
				return static_cast<std::uint32_t>(Guids.size());
			case EditorPayloadType::File:
			case EditorPayloadType::Folder:
				return static_cast<std::uint32_t>(Paths.size());
			default:
				return 0;
			}
		}
	};
}