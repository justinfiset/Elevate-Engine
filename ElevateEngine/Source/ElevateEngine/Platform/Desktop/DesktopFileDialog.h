#pragma once
#ifndef EE_PLATFORM_WEB

#ifndef EE_FILEDIALOG_IMPLEMENTATION
#include <mutex>
#include <thread>
#include <optional>
#include <functional>

import Elevate.Foundations.Files.FileDialog;
#endif

namespace Elevate
{
	class DesktropFileDialog : public FileDialogImpl
	{
	public:
		DesktropFileDialog() = default;
		~DesktropFileDialog()
		{
			if (m_worker.joinable())
			{
				m_worker.join();
			}
		}

		virtual void OpenFile(const std::string& title, const std::string& defaultPathOrFile, const std::vector<std::string>& filters,
			const std::string& filterDescription, bool allowMultiple) override;

		virtual void SaveFile(const std::string& title, const std::string& defaultPathOrFile, const std::vector<std::string>& filters,
			const std::string& filterDescription) override;

		virtual void SelectFolder(const std::string& title, const std::string& defaultPath) override;

	private:
		void RunAsync(std::function<std::string()> operation);

		mutable std::mutex m_mutex;
		std::thread m_worker;
		bool m_isRunning = false;

		std::vector<const char*> ConvertFilters(const std::vector<std::string>& filters) const;
	};
}

#endif