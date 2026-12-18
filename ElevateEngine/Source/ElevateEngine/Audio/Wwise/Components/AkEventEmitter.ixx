module;

#include "Reflection.h"

#include <memory>
#include <string>

export module Elevate.Audio.Wwise.AkEventEmitter;

import Elevate.Core.Scene;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Audio.Wwise.WwiseEventAsset;

export namespace Elevate
{
	class AkEventEmitter : public Component
	{
	public:
		BEGIN_COMPONENT(AkEventEmitter);
		EECATEGORY("Audio");

		void Init() override;
		void Start() override;

		/// Posts the configured Wwise event on this game object.
		void Trigger();

		const EEObjectPtr<WwiseEventAsset>& GetEvent() const
		{
			return m_event;
		}
		void SetEvent(const EEObjectPtr<WwiseEventAsset>& evt)
		{
			m_event = evt;
		}

	private:
		// Wwise event asset to post.
		EEObjectPtr<WwiseEventAsset> m_event{nullptr};
		PROPERTY(m_event);

		// When true, the event is posted automatically on Start().
		bool m_playOnStart = false;
		PROPERTY(m_playOnStart);

		END_COMPONENT();
	};
}
