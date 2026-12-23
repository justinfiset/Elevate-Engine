module;

#include <filesystem>
#include <string>

#include <glm/vec3.hpp>
#include <glm/geometric.hpp>

// todo : remove this from here as the sound engine should not be aware of the editor
#ifdef EE_USES_WWISE
#include <ElevateEngine/Audio/Wwise/DataSources/WwiseDataSource.h>
#ifdef EE_EDITOR_BUILD
#include <ElevateEngine/Audio/Wwise/DataSources/WwiseMergedDataSource.h>
#endif

// Sound Engine
#include <AK/SoundEngine/Common/AkOption.h>
#include <AK/SoundEngine/Common/AkSoundEngine.h>
#include <AK/SoundEngine/Common/AkMemoryMgrModule.h>

// Acoustics
#include <AK/Acoustics/Common/AkAcousticsTypes.h>

// Decoders
#if EE_AUDIO_VORBIS
#include <AK/Plugin/AkVorbisDecoderFactory.h>
#endif

#if EE_AUDIO_OPUS
#include <AK/Plugin/AkOpusDecoderFactory.h>
#endif

#endif // #ifdef EE_USES_WWISE

module Elevate.Audio.Wwise.SoundEngine;

import Elevate.Audio.Object;
import Elevate.Foundations.Assert;
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Paths;
import Elevate.Foundations.Tasks.ITaskScheduler;
import Elevate.Audio.Wwise.WAAPI.Client;
#ifdef EE_EDITOR_BUILD
import Elevate.Audio.Wwise.AssetSync;
#endif

#ifdef EE_USES_WWISE
namespace Elevate::Audio::Wwise
{
	constexpr AkGameObjectID kDefaultEditorListenerID = 0x100000001ULL;

	SoundEngine* CreateWwiseSoundEngine(ITaskScheduler& scheduler)
	{
		return new WwiseSoundEngine(scheduler);
	}

	WwiseSoundEngine::~WwiseSoundEngine() = default;

	WwiseSoundEngine* WwiseSoundEngine::Get()
	{
		return static_cast<WwiseSoundEngine*>(SoundEngine::GetImpl());
	}

	bool WwiseSoundEngine::InitImpl()
	{
		CoreLogger::Info("Initializing Wwise Sound Engine...");

		// Audio Manager
		AK::Option::SetI(AkOption_AudioMgr_NumSamplesPerFrame, 512);

		// Creating the memory manager
		if (AK::MemoryMgr::Init() != AK_Success)
		{
			Assert::That(false, "ERROR: Failed to initialize the Wwise Memory Manager (AK::MemoryMgr::Init()).");
			return false;
		}

		// Initializing the sound engine itself
		if (AK::SoundEngine::Init() != AK_Success)
		{
			Assert::That(false, "ERROR: Failed to initialize the Wwise Sound Engine. (AK::SoundEngine::Init())");
			return false;
		}

		CoreLogger::Trace("Wwise SoundEngine initialized!");

#if EE_WWISE_COMM_ENABLED
		AkCommSettings commSettings;
		AK::Comm::GetDefaultInitSettings(commSettings);

		strncpy_s(commSettings.szAppNetworkName, "Elevate Engine", _TRUNCATE);

		if (AK::Comm::Init(commSettings) != AK_Success)
		{
			CoreLogger::Warn("Wwise Communication initialization failed.");
		}
#endif // EE_WWISE_COMM_ENABLED

		CoreLogger::Info("Wwise Initialized!");

		// Register a fallback listener so editor/preview PostEvent calls work before a scene Camera is active.
		if (AK::SoundEngine::RegisterGameObj(kDefaultEditorListenerID, "EditorDefaultListener") == AK_Success)
		{
			m_currentListenerID = kDefaultEditorListenerID;
			AK::SoundEngine::SetDefaultListeners(&m_currentListenerID, 1);
		}

		PrepareStreamManager();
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

	bool WwiseSoundEngine::IsReadyForEvents() const
	{
		// Init.bnk/Global.bnk are queued during InitImpl(). Posting events before
		// those callbacks are processed produces "Event ID not found" errors.
		return m_bankLoader.IsIdle();
	}

	void WwiseSoundEngine::PrepareStreamManager()
	{
		// Use the platform folder matching the generated Wwise SoundBanks.
#if defined(EE_PLATFORM_WEB)
		const std::string platform = "Web";
#elif defined(EE_PLATFORM_WINDOWS)
		const std::string platform = "Windows";
#else
		const std::string platform = "Linux";
#endif

		// Default to the project's content Wwise output (CWD is typically the project directory).
		const std::filesystem::path basePath = PathResolver::Resolve("content://WwiseProject/GeneratedSoundBanks");
		std::filesystem::path resolvedPath = basePath / platform;
		if (!std::filesystem::exists(resolvedPath))
		{
			// Backward-compat fallback for projects that only generated Windows banks.
			resolvedPath = basePath / "Windows";
		}

		AK::StreamMgr::AddBasePath(resolvedPath.c_str());
		CoreLogger::Info("Wwise SoundBanks base path: {}", resolvedPath.string());

		AK::StreamMgr::SetCurrentLanguage(AKTEXT("English(US)")); // TODO: make language configurable
	}

	void WwiseSoundEngine::PrepareAudio()
	{
		// Init.bnk is required by Wwise. Other banks (e.g. Global.bnk) can be loaded via AkBank components.
		bool initResult = LoadBank("Init.bnk");
		bool globalResult = LoadBank("Global.bnk"); // todo : remove this (we should not even need it anymore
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
		AK::SoundEngine::ProcessBanks();
		AK::SoundEngine::RenderAudio();
	}

	void WwiseSoundEngine::TerminateImpl()
	{
#if EE_WWISE_COMM_ENABLED
		AK::Comm::Term();
#endif

		// Terminate the sound engine
		if (AK::SoundEngine::IsInitialized())
		{
			AK::SoundEngine::Term();
		}

		// Terminate the Memory Manager
		if (AK::MemoryMgr::IsInitialized())
		{
			AK::MemoryMgr::Term();
		}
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

	void WwiseSoundEngine::StopAllImpl(int transitionDurationMs)
	{
		(void)transitionDurationMs;
		AK::SoundEngine::Suspend(true /*renderAnyway*/, true /*fadeOut*/);
		AK::SoundEngine::RenderAudio();
		AK::SoundEngine::StopAll(AK_INVALID_GAME_OBJECT);
		AK::SoundEngine::RenderAudio();
		AK::SoundEngine::WakeupFromSuspend();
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
				CoreLogger::Error("SoundEngine Error : Unable to register gO => (name : {}), (id : {})", obj->GetName(), obj->GetObjectId());
			}
			else
			{
				CoreLogger::Trace("SoundEngine registered gO => (name : {}), (id : {})", obj->GetName(), obj->GetObjectId());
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