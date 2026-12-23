module;

#include <string>
#include <memory>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>

#ifdef EE_USES_WWISE

#define EE_AUDIO_VORBIS 1
#define EE_AUDIO_OPUS 1

#ifdef EE_EDITOR_BUILD
#include <ElevateEngine/Audio/Wwise/DataSources/WwiseMergedDataSource.h>
#endif

#include <AK/SoundEngine/Common/AkTypes.h>

#endif // #ifdef EE_USES_WWISE

export module Elevate.Audio.Wwise.SoundEngine;

#ifdef EE_USES_WWISE

import Elevate.Foundations.Tasks.ITaskScheduler;

import Elevate.Audio.Object;
import Elevate.Audio.SoundEngine;
import Elevate.Audio.Wwise.BankLoader;

export namespace Elevate::Audio::Wwise
{
	SoundEngine* CreateWwiseSoundEngine(ITaskScheduler& scheduler);

	class WwiseSoundEngine : public SoundEngine
	{
	public:
		explicit WwiseSoundEngine(ITaskScheduler& scheduler) : m_bankLoader(scheduler)
		{
		}
		~WwiseSoundEngine() override;

		static WwiseSoundEngine* Get();

		bool LoadBank(std::string_view bankName, std::function<void(bool)> onDone = nullptr)
		{
			return m_bankLoader.LoadBank(bankName, std::move(onDone));
		}

#ifdef EE_EDITOR_BUILD
		virtual std::shared_ptr<WwiseDataSource> GetDataSource();
		void SyncSoundBankAssets(bool forceRefresh = false);
#endif

	protected:
		bool InitImpl() override;
		bool IsReadyForEvents() const override;
		void RenderAudioImpl() override;
		void TerminateImpl() override;
		void WakeUpImpl() override;
		void SuspendImpl(bool renderAnyway, bool fadeOut) override;
		void StopAllImpl(int transitionDurationMs) override;

		void SetDefaultListenerImpl(IAudioObject* obj) override;
		void SetDistanceProbeImpl(IAudioObject* obj) override;
		void UnsetDistanceProbeImpl() override;

		void RegisterGameObjectImpl(IAudioObject* obj) override;
		void UnregisterGameObjectImpl(IAudioObject* obj) override;
		void UpdateObjectPositionImpl(IAudioObject* obj) override;

		void PostEventImpl(const char* eventName, IAudioObject* object) override;
		void PostEventImpl(uint32_t eventId, IAudioObject* object) override;
		void PostEventImpl(const char* eventName) override;
		void PostEventImpl(uint32_t eventId) override;

	private:
		void PrepareStreamManager();
		void PrepareAudio();

	private:
		AkGameObjectID m_currentListenerID = AK_INVALID_GAME_OBJECT;

		WwiseBankLoader m_bankLoader;

		// todo : move in another editor only file
#ifdef EE_EDITOR_BUILD
		std::shared_ptr<WwiseMergedDataSource> m_mergedDataSource;
		std::filesystem::path m_soundBanksRootPath;
		std::uint64_t m_soundBanksFingerprint = 0;
		std::chrono::steady_clock::time_point m_lastSoundBankCheck{};
#endif
	};
}

#endif // #ifdef EE_USES_WWISE
