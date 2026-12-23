module;

#include <string>
#include <memory>
#include <filesystem>

module Elevate.Audio.Wwise.AkBank;

import Elevate.Foundations.CoreLogger;

#ifdef EE_USES_WWISE
import Elevate.Audio.Wwise.SoundEngine;
#endif

namespace Elevate::Audio::Wwise
{
	void AkBank::Init()
	{
#ifdef EE_USES_WWISE
		if (m_loaded || m_bankName.empty())
		{
			return;
		}

		WwiseSoundEngine* engine = WwiseSoundEngine::Get();
		if (!engine)
		{
			CoreLogger::Error("AkBank: WwiseSoundEngine is not initialized, cannot load bank '{}'.", m_bankName);
			return;
		}

		// Accept names with or without .bnk extension.
		std::string bankName = m_bankName;
		if (bankName.size() < 4 || bankName.substr(bankName.size() - 4) != ".bnk")
		{
			bankName += ".bnk";
		}

		m_loaded = engine->LoadBank(bankName.c_str());
		if (m_loaded)
		{
			CoreLogger::Info("AkBank: Loaded sound bank '{}'.", bankName);
		}
		else
		{
			CoreLogger::Error("AkBank: Failed to load sound bank '{}'.", bankName);
		}
#else
		(void)m_bankName;
#endif
	}

	void AkBank::Destroy()
	{
		// Wwise bank unload is intentionally not performed here: banks may be
		// shared across scenes/components. Unload management can be added later.
		m_loaded = false;
	}
}
