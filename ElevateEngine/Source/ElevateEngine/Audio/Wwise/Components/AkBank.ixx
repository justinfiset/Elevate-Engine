module;

#include "Reflection.h"
#include <string>

export module Elevate.Audio.Wwise.AkBank;

import Elevate.Core.Scene;

export namespace Elevate::Audio::Wwise
{
	class AkBank : public Component
	{
	public:
		BEGIN_COMPONENT(AkBank);
		EECATEGORY("Audio");

		void Init() override;
		void Destroy() override;

		const std::string& GetBankName() const
		{
			return m_bankName;
		}
		void SetBankName(const std::string& name)
		{
			m_bankName = name;
		}

	private:
		// Bank name without extension (e.g. "Global"). Loaded from the Wwise
		// soundbank output directory configured by the sound engine.
		std::string m_bankName = "Init";
		PROPERTY(m_bankName);

		bool m_loaded = false;

		END_COMPONENT();
	};
}
