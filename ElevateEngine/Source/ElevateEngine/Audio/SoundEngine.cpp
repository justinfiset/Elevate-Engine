module;

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

module Elevate.Audio.SoundEngine;

import Elevate.Foundations.CoreLogger;
import Elevate.Audio.Object;

Elevate::SoundEngine* Elevate::SoundEngine::Impl = nullptr;

// Return given arguments if no soundengine is used or no valid implementation is provided.
// clang-format off
#if defined(EE_NO_SOUNDENGINE) && (EE_NO_SOUNDENGINE == 1)
#   define EE_CHECK_SOUNDENGINE(...) \
        do { \
            Elevate::CoreLogger::CWarning(true, "SoundEngine call ignored: EE_NO_SOUNDENGINE is active."); \
            return __VA_ARGS__; \
        } while(0)
#else
#   define EE_CHECK_SOUNDENGINE(...) \
        do { \
            if (!Impl) { \
                Elevate::CoreLogger::CError(true, "SoundEngine call failed: Impl is nullptr."); \
                return __VA_ARGS__; \
            } \
        } while(0)
#endif
// clang-format on

namespace
{
	struct PendingEventCall
	{
		Elevate::IAudioObject* Object = nullptr;
		std::function<void()> Invoke;
	};

	std::vector<Elevate::IAudioObject*> g_pendingGameObjects;
	std::vector<PendingEventCall> g_pendingEvents;

	void QueueGameObject(Elevate::IAudioObject* obj)
	{
		if (obj && std::find(g_pendingGameObjects.begin(), g_pendingGameObjects.end(), obj) == g_pendingGameObjects.end())
		{
			g_pendingGameObjects.push_back(obj);
		}
	}

	void RemoveGameObjectFromQueue(Elevate::IAudioObject* obj)
	{
		g_pendingGameObjects.erase(std::remove(g_pendingGameObjects.begin(), g_pendingGameObjects.end(), obj), g_pendingGameObjects.end());
	}

	void FlushPendingGameObjects()
	{
		// These public calls re-enter this module with s_audioEngineInitialized
		// already set, so they go straight to the platform implementation.
		for (Elevate::IAudioObject* obj : g_pendingGameObjects)
		{
			Elevate::SoundEngine::RegisterGameObject(obj);
			Elevate::SoundEngine::UpdatePosition(obj);
		}
		g_pendingGameObjects.clear();
	}

	void QueueEvent(Elevate::IAudioObject* obj, std::function<void()> invoke)
	{
		g_pendingEvents.push_back({obj, std::move(invoke)});
	}

	void RemoveEventsFromQueue(Elevate::IAudioObject* obj)
	{
		if (!obj)
		{
			return;
		}
		g_pendingEvents.erase(
			std::remove_if(g_pendingEvents.begin(), g_pendingEvents.end(), [obj](const PendingEventCall& call) { return call.Object == obj; }),
			g_pendingEvents.end());
	}

	void FlushPendingEvents()
	{
		const std::vector<PendingEventCall> pendingEvents = g_pendingEvents;
		g_pendingEvents.clear();
		for (const PendingEventCall& call : pendingEvents)
		{
			if (call.Invoke)
			{
				call.Invoke();
			}
		}
	}
}

bool Elevate::SoundEngine::Init()
{
	EE_CHECK_SOUNDENGINE(false);

	if (s_audioEngineInitialized)
	{
		CoreLogger::CWarn(true, "SoundEngine::Init() called but the sound engine is already initialized.");
		return true;
	}

	bool result = Impl->InitImpl();
	CoreLogger::CError(result, "Error (SoundEngine::Init) : Could not initialize the sound engine.");
	s_audioEngineInitialized = result;

	if (result)
	{
		FlushPendingGameObjects();

		// Events may still need asynchronous banks (for example Global.bnk on
		// Web). Update() flushes them once the implementation reports ready.
		Elevate::SoundEngine::Update();
	}
	return result;
}

void Elevate::SoundEngine::Update()
{
	if (!s_audioEngineInitialized || !Impl || !Impl->IsReadyForEvents())
	{
		return;
	}

	FlushPendingEvents();
}

void Elevate::SoundEngine::RenderAudio()
{
	EE_CHECK_SOUNDENGINE();
	if (!s_audioEngineInitialized)
	{
		return;
	}
	Impl->RenderAudioImpl();
}

void Elevate::SoundEngine::Terminate()
{
	EE_CHECK_SOUNDENGINE();
	if (s_audioEngineInitialized)
	{
		Impl->TerminateImpl();
	}
	s_audioEngineInitialized = false;
	g_pendingGameObjects.clear();
	g_pendingEvents.clear();
}

void Elevate::SoundEngine::SetDefaultListener(IAudioObject* obj)
{
	EE_CHECK_SOUNDENGINE();
	Impl->SetDefaultListenerImpl(obj);
}

void Elevate::SoundEngine::SetDistanceProbe(IAudioObject* obj)
{
	EE_CHECK_SOUNDENGINE();
	Impl->SetDistanceProbeImpl(obj);
}

void Elevate::SoundEngine::UnsetDistanceProbe()
{
	EE_CHECK_SOUNDENGINE();
	Impl->UnsetDistanceProbeImpl();
}

void Elevate::SoundEngine::RegisterGameObject(IAudioObject* obj)
{
	EE_CHECK_SOUNDENGINE();
	if (!s_audioEngineInitialized)
	{
		// Web builds initialize the sound engine on first user input, which
		// happens after the scene (and its game objects) has been created.
		QueueGameObject(obj);
		return;
	}
	Impl->RegisterGameObjectImpl(obj);
}

void Elevate::SoundEngine::UnregisterGameObject(IAudioObject* obj)
{
	EE_CHECK_SOUNDENGINE();
	RemoveGameObjectFromQueue(obj);
	RemoveEventsFromQueue(obj);
	if (s_audioEngineInitialized)
	{
		Impl->UnregisterGameObjectImpl(obj);
	}
}

void Elevate::SoundEngine::UpdatePosition(IAudioObject* obj)
{
	EE_CHECK_SOUNDENGINE();
	if (!s_audioEngineInitialized)
	{
		return;
	}
	Impl->UpdateObjectPositionImpl(obj);
}

void Elevate::SoundEngine::PostEvent(const char* eventName, IAudioObject* object)
{
	EE_CHECK_SOUNDENGINE();
	if (!eventName)
	{
		return;
	}

	if (!s_audioEngineInitialized || !Impl->IsReadyForEvents())
	{
		const std::string name = eventName;
		QueueEvent(object, [name, object]() { Elevate::SoundEngine::PostEvent(name.c_str(), object); });
		return;
	}

	Impl->PostEventImpl(eventName, object);
}

void Elevate::SoundEngine::PostEvent(uint32_t eventId, IAudioObject* object)
{
	EE_CHECK_SOUNDENGINE();
	if (!s_audioEngineInitialized || !Impl->IsReadyForEvents())
	{
		QueueEvent(object, [eventId, object]() { Elevate::SoundEngine::PostEvent(eventId, object); });
		return;
	}
	Impl->PostEventImpl(eventId, object);
}

void Elevate::SoundEngine::PostEvent(const char* eventName)
{
	EE_CHECK_SOUNDENGINE();
	if (!eventName)
	{
		return;
	}
	if (!s_audioEngineInitialized || !Impl->IsReadyForEvents())
	{
		const std::string name = eventName;
		QueueEvent(nullptr, [name]() { Elevate::SoundEngine::PostEvent(name.c_str()); });
		return;
	}
	Impl->PostEventImpl(eventName);
}

void Elevate::SoundEngine::PostEvent(uint32_t eventId)
{
	EE_CHECK_SOUNDENGINE();
	if (!s_audioEngineInitialized || !Impl->IsReadyForEvents())
	{
		QueueEvent(nullptr, [eventId]() { Elevate::SoundEngine::PostEvent(eventId); });
		return;
	}
	Impl->PostEventImpl(eventId);
}

void Elevate::SoundEngine::Wakeup()
{
	EE_CHECK_SOUNDENGINE();
	if (!s_audioEngineInitialized)
	{
		return;
	}
	Impl->WakeUpImpl();
}

void Elevate::SoundEngine::Suspend(bool renderAnyway, bool fadeOut)
{
	EE_CHECK_SOUNDENGINE();
	if (!s_audioEngineInitialized)
	{
		return;
	}
	Impl->SuspendImpl(renderAnyway, fadeOut);
}

void Elevate::SoundEngine::StopAll(int transitionDurationMs)
{
	EE_CHECK_SOUNDENGINE();
	if (!s_audioEngineInitialized)
	{
		return;
	}
	Impl->StopAllImpl(transitionDurationMs);
}

Elevate::SoundEngine* Elevate::SoundEngine::GetImpl()
{
	return Impl;
}