module;

#include "Reflection.h"

#include <cstdint>
#include <string>

export module Elevate.Audio.Wwise.WwiseEventAsset;

import Elevate.Core.Assets.Asset;

export namespace Elevate
{
	class WwiseEventAsset : public Asset
	{
		BEGIN_OBJECT(WwiseEventAsset, EE_Asset("Wwise Event", ".wwevent", EE_CreateAssetMenu, EE_AssetColor(0.20f, 0.65f, 0.85f)));

	public:
		const std::string& GetEventName() const
		{
			return m_eventName;
		}
		void SetEventName(const std::string& name)
		{
			m_eventName = name;
		}

		uint32_t GetEventId() const
		{
			return static_cast<uint32_t>(m_eventId);
		}
		void SetEventId(uint32_t id)
		{
			m_eventId = static_cast<int>(id);
		}

		const std::string& GetEventGuid() const
		{
			return m_eventGuid;
		}
		void SetEventGuid(const std::string& guid)
		{
			m_eventGuid = guid;
		}

		bool IsValid() const
		{
			return m_eventId != 0 || !m_eventName.empty();
		}

	private:
		// Wwise event name (e.g. "Play_Pistol_Shot"). Used when Event ID is 0.
		std::string m_eventName = "";
		PROPERTY(m_eventName);

		// Wwise ShortID. When non-zero, posting by ID is preferred.
		int m_eventId = 0;
		PROPERTY(m_eventId);

		// Optional Wwise GUID for reference/debugging.
		std::string m_eventGuid = "";
		PROPERTY(m_eventGuid);

		END_OBJECT_CUSTOM();
		DECLARE_AUTO_OBJECT_LAYOUT();
	};
}
