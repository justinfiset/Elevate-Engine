module;

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#ifdef _WIN32

// Prevent double definition warning
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#define NOMINMAX
#include <windows.h>
#endif

#include <AK/SoundEngine/Common/AkTypes.h>
#include <AK/SoundEngine/Common/AkCallback.h>
#include <AK/SoundEngine/Common/AkSoundEngine.h>

export module Elevate.Audio.Wwise.BankLoader;

import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Tasks.ITaskScheduler;
import Elevate.Foundations.Tasks.TaskAffinity;
import Elevate.Foundations.Tasks.TaskDescriptor;
import Elevate.Foundations.Tasks.TaskPriority;
import Elevate.Audio.Wwise.BankLoadContext;

namespace
{
#ifdef _WIN32
	std::wstring ToAkOSChar(std::string_view s) // UTF-8 -> UTF-16
	{
		if (s.empty())
		{
			return {};
		}
		int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
		std::wstring out(n, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
		return out;
	}
#else
	std::string ToAkOSChar(std::string_view s)
	{
		return std::string(s);
	}
#endif
}

export namespace Elevate::Audio::Wwise
{
	// Loads Wwise SoundBanks without blocking the calling thread.
	// The completion callback always runs on the main thread (through the task scheduler).
	// The scheduler and this loader must outlive every pending load.
	class WwiseBankLoader
	{
	public:
		explicit WwiseBankLoader(ITaskScheduler& scheduler) : m_scheduler(scheduler)
		{
		}

		~WwiseBankLoader() = default;

		WwiseBankLoader(const WwiseBankLoader&) = delete;
		WwiseBankLoader& operator=(const WwiseBankLoader&) = delete;

		// Returns true if the request was queued (NOT that the bank is loaded yet).
		// onDone(success) is invoked later on the main thread.
		bool LoadBank(std::string_view bankName, std::function<void(bool)> onDone = nullptr)
		{
			auto* context = new WwiseBankLoadContext();
			context->BankName = std::string(bankName);

			// Called from a Wwise thread: only hop to the main thread, touch nothing else.
			context->CompletionCallback = [this, onDone = std::move(onDone)](bool ok)
			{
				TaskDescriptor descriptor;
				descriptor.Name = "Wwise bank loaded";
				descriptor.Affinity = TaskAffinity::MainThread;
				descriptor.Priority = TaskPriority::Normal;

				m_scheduler.Submit(std::move(descriptor),
					[this, onDone, ok]()
					{
						--m_pending;
						if (onDone)
						{
							onDone(ok);
						}
					});
			};

			++m_pending;

			auto name = ToAkOSChar(bankName);
			AkBankCallbackFunc callback = &WwiseBankLoader::OnBankLoaded;
			AkBankID bankID = 0; // not used
			AKRESULT result = AK::SoundEngine::LoadBank(name.c_str(), callback, context, bankID);

			if (result != AK_Success)
			{
				// Not queued, so Wwise will never call back: finish it ourselves.
				CoreLogger::Error("Failed to queue SoundBank '{}' (AKRESULT: {})", context->BankName, static_cast<int>(result));
				std::unique_ptr<WwiseBankLoadContext> owned(context);
				owned->CompletionCallback(false);
				return false;
			}

			return true;
		}

		/*
		* Returns true if no bank load is pending.
		*/
		bool IsIdle() const
		{
			return m_pending.load() == 0;
		}

		/*
		* Returns true if no bank load is pending.
		*/
		bool AreBanksReady() const
		{
			return m_pending.load() == 0;
		}

	private:
		// Runs on a Wwise thread.
		static void OnBankLoaded(AkUInt32 bankID, const void* /*inMemoryBankPtr*/, AKRESULT loadResult, void* cookie)
		{
			std::unique_ptr<WwiseBankLoadContext> context(static_cast<WwiseBankLoadContext*>(cookie));

			const bool ok = (loadResult == AK_Success || loadResult == AK_BankAlreadyLoaded);
			if (ok)
			{
				CoreLogger::Trace("Loaded SoundBank '{}' (ID: {})", context->BankName, bankID);
			}
			else
			{
				CoreLogger::Error("Failed to load SoundBank '{}' (ID: {}) (AKRESULT: {})", context->BankName, bankID, static_cast<int>(loadResult));
			}

			if (context->CompletionCallback)
			{
				context->CompletionCallback(ok);
			}
		}

		ITaskScheduler& m_scheduler;
		std::atomic<int> m_pending{0};
	};
}
