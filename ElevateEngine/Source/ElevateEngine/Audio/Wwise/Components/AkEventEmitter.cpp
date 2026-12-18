module;

#include "Reflection.h"

#include <memory>
#include <string>

module Elevate.Audio.Wwise.AkEventEmitter;

import Elevate.Foundations.CoreLogger;
import Elevate.Audio.SoundEngine;
import Elevate.Audio.Wwise.WwiseEventAsset;

namespace Elevate
{
	void AkEventEmitter::Init()
	{
	}

	void AkEventEmitter::Start()
	{
		if (m_playOnStart)
		{
			Trigger();
		}
	}

	void AkEventEmitter::Trigger()
	{
		std::shared_ptr<WwiseEventAsset> evt = m_event.ToShared();
		if (!evt)
		{
			CoreLogger::Warn("AkEventEmitter: No Wwise event asset assigned on '{}'.", gameObject ? gameObject->GetName() : "<null>");
			return;
		}

		if (!evt->IsValid())
		{
			CoreLogger::Warn("AkEventEmitter: Wwise event asset '{}' has no event name/id.", evt->GetName());
			return;
		}

		const uint32_t eventId = evt->GetEventId();
		const std::string& eventName = evt->GetEventName();

		if (eventId != 0)
		{
			SoundEngine::PostEvent(eventId, gameObject);
		}
		else
		{
			SoundEngine::PostEvent(eventName.c_str(), gameObject);
		}
	}
}
