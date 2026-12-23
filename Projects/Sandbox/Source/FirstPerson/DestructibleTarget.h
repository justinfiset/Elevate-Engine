#pragma once

#include "Reflection.h"

import Elevate.Core.Scene;
import Elevate.Core.Objects.ObjectPtr;

#ifdef EE_USES_WWISE
import Elevate.Audio.Wwise.WwiseEventAsset;
#endif

namespace Sandbox
{
	class DestructibleTarget : public Elevate::Component
	{
	public:
		BEGIN_COMPONENT(DestructibleTarget);

		void Init() override;

		// Returns remaining health after applying damage.
		float ApplyDamage(float damage);

		bool IsDestroyed() const
		{
			return m_destroyed;
		}

	private:
		float m_health = 100.0f;
		PROPERTY(m_health);

		float m_maxHealth = 100.0f;
		PROPERTY(m_maxHealth);

#ifdef EE_USES_WWISE
		// Posted when health reaches 0.
		Elevate::EEObjectPtr<Elevate::WwiseEventAsset> m_destroyedEvent{nullptr};
		PROPERTY(m_destroyedEvent);
#endif

		bool m_destroyed = false;

		END_COMPONENT();
	};
}
