module;

#include <cstdint>

export module Elevate.Audio.SoundEngine;

import Elevate.Audio.Object;

export namespace Elevate
{
	class SoundEngine
	{
	public:
		SoundEngine() = default;
		virtual ~SoundEngine() = default;

		static void SetImplementation(SoundEngine* implementation)
		{
			Impl = implementation;
		}

		static bool Init();

		static void EnsureInitialized()
		{
			if (!s_audioEngineInitialized)
			{
				Init();
			}

#ifdef EE_PLATFORM_WEB
			// Browsers can suspend the audio context until a user gesture. The
			// input events that call this are that gesture, so wake Wwise here.
			if (s_audioEngineInitialized)
			{
				Wakeup();
			}
#endif
		}

		// Called once per frame after scheduler/main-thread callbacks have run.
		static void Update();

		static void RenderAudio();
		static void Terminate();

		static void SetDefaultListener(IAudioObject* obj);
		static void SetDistanceProbe(IAudioObject* obj);
		static void UnsetDistanceProbe();

		static void RegisterGameObject(IAudioObject* obj);
		static void UnregisterGameObject(IAudioObject* obj);
		static void UpdatePosition(IAudioObject* obj);

		static void PostEvent(const char* eventName, IAudioObject* object);
		static void PostEvent(uint32_t eventId, IAudioObject* object);
		static void PostEvent(const char* eventName);
		static void PostEvent(uint32_t eventId);

		static void Wakeup();
		static void Suspend(bool renderAnyway = false, bool fadeOut = true);
		static void StopAll(int transitionDurationMs = 200);

		static SoundEngine* GetImpl();

	protected:
		virtual bool InitImpl() = 0;

		// Implementations that load banks asynchronously can return false here
		// so queued events wait until their banks are ready.
		virtual bool IsReadyForEvents() const
		{
			return true;
		}

		virtual void RenderAudioImpl() = 0;
		virtual void TerminateImpl() = 0;

		virtual void WakeUpImpl() = 0;
		virtual void SuspendImpl(bool renderAnyway, bool fadeOut) = 0;
		virtual void StopAllImpl(int transitionDurationMs) = 0;

		virtual void SetDefaultListenerImpl(IAudioObject* obj) = 0;
		virtual void SetDistanceProbeImpl(IAudioObject* obj) = 0;
		virtual void UnsetDistanceProbeImpl() = 0;

		virtual void RegisterGameObjectImpl(IAudioObject* obj) = 0;
		virtual void UnregisterGameObjectImpl(IAudioObject* obj) = 0;
		virtual void UpdateObjectPositionImpl(IAudioObject* obj) = 0;

		virtual void PostEventImpl(const char* eventName, IAudioObject* object) = 0;
		virtual void PostEventImpl(uint32_t eventName, IAudioObject* object) = 0;
		virtual void PostEventImpl(const char* eventName) = 0;
		virtual void PostEventImpl(uint32_t eventName) = 0;

	private:
		static SoundEngine* Impl;
		static inline bool s_audioEngineInitialized = false;
	};
}