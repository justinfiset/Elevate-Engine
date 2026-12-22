#include "DestructibleTarget.h"

#include <algorithm>

import Elevate.Core.Scene;
import Elevate.Core.Application.GameContext;

#ifdef EE_USES_WWISE
import Elevate.Audio.Object;
import Elevate.Audio.SoundEngine;
import Elevate.Audio.Wwise.WwiseEventAsset;
#endif

namespace Sandbox
{
	void DestructibleTarget::Init()
	{
		m_destroyed = false;
		if (m_maxHealth > 0.0f && m_health <= 0.0f)
		{
			m_health = m_maxHealth;
		}
	}

	float DestructibleTarget::ApplyDamage(float damage)
	{
		if (m_destroyed || damage <= 0.0f || !gameObject)
		{
			return m_health;
		}

		m_health = std::max(0.0f, m_health - damage);
		if (m_health > 0.0f)
		{
			return m_health;
		}

		m_destroyed = true;

#ifdef EE_USES_WWISE
		if (auto destroyedEvent = m_destroyedEvent.ToShared(); destroyedEvent && destroyedEvent->IsValid())
		{
			auto* emitter = static_cast<Elevate::IAudioObject*>(gameObject);
			if (destroyedEvent->GetEventId() != 0)
			{
				Elevate::SoundEngine::PostEvent(destroyedEvent->GetEventId(), emitter);
			}
			else
			{
				Elevate::SoundEngine::PostEvent(destroyedEvent->GetEventName().c_str(), emitter);
			}
		}
#endif

		gameObject->Destroy();
		return m_health;
	}
}
