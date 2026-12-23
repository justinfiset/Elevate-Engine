module;

#include <memory>

export module Elevate.UI.DI;

// Foundations
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Services;
// UI
import Elevate.UI.Manager;

export namespace Elevate
{
	class UIServiceModule : public IServiceModule
	{
	public:
		void Register(ServiceCollection& services) override
		{
			services.RegisterSingleton<UI::Manager, UI::Manager>();

			CoreLogger::Info("UI Service Module Registered.");
		}
	};
}
