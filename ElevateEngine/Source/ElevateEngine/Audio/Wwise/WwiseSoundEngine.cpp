module;

#include <filesystem>

#include <glm/vec3.hpp>
#include <glm/geometric.hpp>

#ifdef EE_USES_WWISE
#include <ElevateEngine/Audio/Ak/Common/AkFilePackageLowLevelIODeferred.h>
#include <ElevateEngine/Audio/Wwise/DataSources/WwiseDataSource.h>
#ifdef EE_EDITOR_BUILD
#include <ElevateEngine/Audio/Wwise/DataSources/WwiseMergedDataSource.h>
#endif
// Sound Engine
#include <AK/SoundEngine/Common/AkSoundEngine.h>
#include <AK/SoundEngine/Common/AkMemoryMgr.h>
#include <AK/SoundEngine/Common/IAkStreamMgr.h>
#include <AK/SoundEngine/Common/AkMemoryMgrModule.h>
#include <AK/SoundEngine/Common/AkStreamMgrModule.h>

// Spatial audio
#include <AK/SpatialAudio/Common/AkSpatialAudio.h>
#include <AK/Tools/Common/AkPlatformFuncs.h>

// Decoders
#if EE_AUDIO_VORBIS
#include <AK/Plugin/AkVorbisDecoderFactory.h> // This is necessary to be able to play vorbis files
#endif										  // EE_AUDIO_VORBIS
#if EE_AUDIO_OPUS
#include <AK/Plugin/AkOpusDecoderFactory.h> // This is necessary to be able to play opus files
#endif										// EE_AUDIO_OPUS

// Wwise Communication
#ifndef AK_OPTIMIZED // Keep the following header out in release mode
#include <AK/Comm/AkCommunication.h>
#endif // AK_OPTIMIZED

#endif // #ifdef EE_USES_WWISE

module Elevate.Audio.Wwise.SoundEngine;

import Elevate.Audio.Object;
import Elevate.Foundations.Assert;
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Paths;
import Elevate.Audio.Wwise.WAAPI.Client;
#ifdef EE_EDITOR_BUILD
import Elevate.Audio.Wwise.AssetSync;
#endif

#ifdef EE_USES_WWISE
namespace Elevate
{
	namespace
	{
		constexpr AkGameObjectID kDefaultEditorListenerID = 0x100000001ULL;
	}
	WwiseSoundEngine* WwiseSoundEngine::Get()
	{
		return static_cast<WwiseSoundEngine*>(SoundEngine::GetImpl());
	}

	bool WwiseSoundEngine::LoadBank(const wchar_t* bankName)
	{
		AkBankID bankID; // Not used
		AKRESULT res = AK::SoundEngine::LoadBank(bankName, bankID);
		bool success = (res == AK_Success || res == AK_BankAlreadyLoaded);

		if (!success)
		{
			std::string nameAsStr = std::filesystem::path(bankName).string();
			CoreLogger::Error("ERROR: Failed to load SoundBank : {} (AKRESULT: {})", nameAsStr, static_cast<int>(res));
		}
		return success;
	}

	bool WwiseSoundEngine::LoadBank(const std::wstring& bankName)
	{
		return LoadBank(bankName.c_str());
	}

	bool WwiseSoundEngine::LoadBank(const char* bankName)
	{
		AkBankID bankID; // Not used
		AKRESULT res = AK::SoundEngine::LoadBank(bankName, bankID);
		bool success = (res == AK_Success || res == AK_BankAlreadyLoaded);
		CoreLogger::CError(success, "ERROR: Failed to load SoundBank : {} (AKRESULT: {})", bankName, static_cast<int>(res));
		return success;
	}

	bool WwiseSoundEngine::LoadBank(const std::string& bankName)
	{
		return LoadBank(bankName.c_str());
	}

	bool WwiseSoundEngine::InitImpl()
	{
		CoreLogger::Info("Initializing Wwise Sound Engine...");

		// Creating the memory manager
		AkMemSettings memorySettings;
		AK::MemoryMgr::GetDefaultSettings(memorySettings);
		if (AK::MemoryMgr::Init(&memorySettings) != AK_Success)
		{
			Assert::That(false, "ERROR: Failed to initialize the Wwise memory manager.");
			return false;
		}
		else
		{
			CoreLogger::Trace("Wwise memory manager initialized!");
		}

		// Creating the stream manager
		AkStreamMgrSettings streamSettings;
		AK::StreamMgr::GetDefaultSettings(streamSettings);
		if (!AK::StreamMgr::Create(streamSettings))
		{
			Assert::That(false, "ERROR: Failed to create the Wwise stream manager.");
			return false;
		}
		else
		{
			CoreLogger::Trace("Wwise stream manager initialized!");
		}

		// Creating a streaming device
		AkDeviceSettings deviceSettings;
		AK::StreamMgr::GetDefaultDeviceSettings(deviceSettings);

		m_lowLevelIO = std::make_unique<CAkFilePackageLowLevelIODeferred>();
		if (m_lowLevelIO->Init(deviceSettings) != AK_Success)
		{
			Assert::That(false, "ERROR: Failed to create the Wwise streaming device and low-level I/O system.");
			return false;
		}
		else
		{
			CoreLogger::Trace("Wwise streaming device and low-level I/O initialized!");
		}

		// Initializing the sound engine itself
		AkInitSettings initSettings;
		AK::SoundEngine::GetDefaultInitSettings(initSettings);

		AkPlatformInitSettings platformInitSettings;
		AK::SoundEngine::GetDefaultPlatformInitSettings(platformInitSettings);

		if (AK::SoundEngine::Init(&initSettings, &platformInitSettings) != AK_Success)
		{
			Assert::That(false, "ERROR: Failded to initialize the Sound Engine.");
			return false;
		}
		else
		{
			CoreLogger::Trace("Wwise SoundEngine initialized!");
		}

		// Initializing the interactive music engine
		AkSpatialAudioInitSettings spatialAudioSettings;
		if (AK::SpatialAudio::Init(spatialAudioSettings) != AK_Success)
		{
			Assert::That(false, "ERROR: Failded to initialize Spatial Audio.");
			return false;
		}
		else
		{
			CoreLogger::Trace("Wwise Spatial Audio initialized!");
		}

#ifndef AK_OPTIMIZED
		AkCommSettings communicationSettings;
		AK::Comm::GetDefaultInitSettings(communicationSettings);
		if (AK::Comm::Init(communicationSettings) != AK_Success)
		{
			Assert::That(false, "ERROR: Failded to initialize Wwise communication.");
			return false;
		}
		else
		{
			CoreLogger::Trace("Wwise communication initialized!");
		}
#endif // AK_OPTIMIZED

		CoreLogger::Info("Wwise Initialized!");

		// Register a fallback listener so editor/preview PostEvent calls work before a scene Camera is active.
		if (AK::SoundEngine::RegisterGameObj(kDefaultEditorListenerID, "EditorDefaultListener") == AK_Success)
		{
			m_currentListenerID = kDefaultEditorListenerID;
			AK::SoundEngine::SetDefaultListeners(&m_currentListenerID, 1);
		}

		PrepareAudio();

#ifdef EE_EDITOR_BUILD
		// todo move to a setting somewhere
		// this is our test impl to check and discover wwise elemetns from the file browser
		// Project layout stores the .wproj under Content/WwiseProject (see Sandbox).
		std::string wwiseProjectPath = PathResolver::Resolve("content://WwiseProject").string(); // todo get from the user
		std::string rootOutputPath = PathResolver::Resolve("content://WwiseProject/GeneratedSoundBanks").string();
		std::string currentPlatform = "Windows"; // todo set via macros

		m_mergedDataSource.reset(new WwiseMergedDataSource(wwiseProjectPath, rootOutputPath, currentPlatform));
		m_mergedDataSource->InitializeSource();

		m_soundBanksRootPath = rootOutputPath;
		m_soundBanksFingerprint = WwiseAssetSync::ComputeSoundBanksFingerprint(m_soundBanksRootPath);
		m_lastSoundBankCheck = std::chrono::steady_clock::now();
		SyncSoundBankAssets(false);

		// todo add a check to check if we use waapi
		WAAPIClient::Get(); // Simply force the creation of the instance.
#endif

		return true;
	}

	void WwiseSoundEngine::PrepareAudio()
	{
		// Default to the project's content Wwise output (CWD is typically the project directory).
		auto resolvedPath =
			PathResolver::Resolve("content://WwiseProject/GeneratedSoundBanks/Windows"); // todo move to constants and use the wwise project setting
		m_lowLevelIO->SetBasePath(resolvedPath.c_str());
		// todo : do not hardcode the version here either

		AK::StreamMgr::SetCurrentLanguage(AKTEXT("English(US)")); // TODO: make language configurable

		// Init.bnk is required by Wwise. Other banks (e.g. Global.bnk) can be loaded via AkBank components.
		bool initResult = LoadBank(L"Init.bnk");
		if (std::filesystem::exists(resolvedPath / "Global.bnk"))
		{
			LoadBank(L"Global.bnk"); // todo : remove this
		}
		Assert::That(initResult,
			"ERROR: Failed to load Init.bnk. Check that the Wwise project has been built and that the generated banks are in the correct location.");
		CoreLogger::CInfo(!initResult, "Loaded Init.bnk");
	}

	void WwiseSoundEngine::RenderAudioImpl()
	{
#ifdef EE_EDITOR_BUILD
		if (!m_soundBanksRootPath.empty())
		{
			const auto now = std::chrono::steady_clock::now();
			if (now - m_lastSoundBankCheck >= std::chrono::seconds(2))
			{
				m_lastSoundBankCheck = now;
				const std::uint64_t currentFingerprint = WwiseAssetSync::ComputeSoundBanksFingerprint(m_soundBanksRootPath);
				if (currentFingerprint != 0 && currentFingerprint != m_soundBanksFingerprint)
				{
					m_soundBanksFingerprint = currentFingerprint;
					SyncSoundBankAssets(true);
				}
			}
		}
#endif
		AK::SoundEngine::RenderAudio();
	}

	void WwiseSoundEngine::TerminateImpl()
	{
#ifndef AK_OPTIMIZED
		AK::Comm::Term();
#endif // AK_OPTIMIZED

		AK::SoundEngine::Term();

		m_lowLevelIO->Term();

		if (AK::IAkStreamMgr::Get())
		{
			AK::IAkStreamMgr::Get()->Destroy();
		}

		AK::MemoryMgr::Term();
	}

	void WwiseSoundEngine::WakeUpImpl()
	{
		// todo add the delay in ms option
		AK::SoundEngine::WakeupFromSuspend();
		AK::SoundEngine::RenderAudio();
	}

	void WwiseSoundEngine::SuspendImpl(bool renderAnyway, bool fadeOut)
	{
		AK::SoundEngine::Suspend(renderAnyway, fadeOut);
	}

	void WwiseSoundEngine::SetDefaultListenerImpl(IAudioObject* obj)
	{
		if (obj)
		{
			m_currentListenerID = obj->GetObjectId();
			AK::SoundEngine::SetDefaultListeners(&m_currentListenerID, 1);
		}
	}

	void WwiseSoundEngine::SetDistanceProbeImpl(IAudioObject* obj)
	{
		if (obj)
		{
			AK::SoundEngine::SetDistanceProbe(m_currentListenerID, obj->GetObjectId());
		}
	}

	void WwiseSoundEngine::UnsetDistanceProbeImpl()
	{
		AK::SoundEngine::SetDistanceProbe(m_currentListenerID, m_currentListenerID);
	}

	void WwiseSoundEngine::RegisterGameObjectImpl(IAudioObject* obj)
	{
		if (obj)
		{
			AkGameObjectID id = obj->GetObjectId();
			if (AK::SoundEngine::RegisterGameObj(id, obj->GetName().c_str()) != AK_Success)
			{
				CoreLogger::Error("SoundEngine Error : Unable to register gO => (name : {}), (id : {})", obj->GetObjectId(), obj->GetName().c_str());
			}
			else
			{
				CoreLogger::Trace("SoundEngine registed gO => (name : {}), (id : {})", obj->GetObjectId(), obj->GetName().c_str());
			}
		}
	}

	void WwiseSoundEngine::UnregisterGameObjectImpl(IAudioObject* obj)
	{
		if (obj)
		{
			AkGameObjectID id = obj->GetObjectId();
			AK::SoundEngine::UnregisterGameObj(id);
			if (id == m_currentListenerID)
			{
				m_currentListenerID = kDefaultEditorListenerID;
				AK::SoundEngine::SetDefaultListeners(&m_currentListenerID, 1);
			}
		}
	}

	void WwiseSoundEngine::UpdateObjectPositionImpl(IAudioObject* obj)
	{
		if (obj)
		{
			const glm::vec3 objectPosition = obj->GetPosition();
			AkGameObjectID id = obj->GetObjectId();

			glm::vec3 top = glm::normalize(obj->GetUp());
			glm::vec3 front = glm::normalize(obj->GetForward());

			AkSoundPosition soundPosition;
			soundPosition.SetPosition(objectPosition.x, objectPosition.y, objectPosition.z);
			soundPosition.SetOrientation(front.x, front.y, front.z, top.x, top.y, top.z);

			if (AK::SoundEngine::SetPosition(id, soundPosition) == AK_InvalidParameter)
			{
				CoreLogger::Error("SoundEngine Error : could not set the transform values for {} with values [{}, {}, {}]", obj->GetName(), objectPosition.x,
					objectPosition.y, objectPosition.z);
			}
		}
	}

	void WwiseSoundEngine::PostEventImpl(const char* eventName, IAudioObject* obj)
	{
		if (obj)
		{
			AkGameObjectID id = obj->GetObjectId();
			AK::SoundEngine::PostEvent(eventName, id);
		}
		else
		{
			CoreLogger::Error("Error (WwiseSoundEngine::PostEventImpl) : Cannot play an event on a null IAudioObject.");
		}
	}

	void WwiseSoundEngine::PostEventImpl(uint32_t eventId, IAudioObject* obj)
	{
		if (obj)
		{
			AkGameObjectID id = obj->GetObjectId();
			AK::SoundEngine::PostEvent(eventId, id);
		}
		else
		{
			CoreLogger::Error("Error (WwiseSoundEngine::PostEventImpl) : Cannot play an event on a null IAudioObject.");
		}
	}

	void WwiseSoundEngine::PostEventImpl(const char* eventName)
	{
		AK::SoundEngine::PostEvent(eventName, m_currentListenerID);
	}

	void WwiseSoundEngine::PostEventImpl(uint32_t eventId)
	{
		AK::SoundEngine::PostEvent(eventId, m_currentListenerID);
	}

#ifdef EE_EDITOR_BUILD
	std::shared_ptr<WwiseDataSource> WwiseSoundEngine::GetDataSource()
	{
		return m_mergedDataSource;
	}

	void WwiseSoundEngine::SyncSoundBankAssets(bool forceRefresh)
	{
		if (!m_mergedDataSource)
		{
			return;
		}
		if (forceRefresh)
		{
			m_mergedDataSource->RefreshSource();
		}
		WwiseAssetSync::SyncAll(m_mergedDataSource->GetItems().lock(), m_mergedDataSource->GetProjectDBItems().lock());
	}
#endif
}

#endif // #ifdef EE_USES_WWISE