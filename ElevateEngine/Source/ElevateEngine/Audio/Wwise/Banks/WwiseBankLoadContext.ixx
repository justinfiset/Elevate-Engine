module;

#include <functional>
#include <string>

export module Elevate.Audio.Wwise.BankLoadContext;

export namespace Elevate::Audio::Wwise
{
	// Heap-allocated per load and passed to Wwise as the callback cookie.
	// Ownership is taken back (std::unique_ptr) inside the Wwise callback.
	struct WwiseBankLoadContext
	{
		std::string BankName;
		std::function<void(bool)> CompletionCallback;
	};
}
