module;

#define _SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING

#include <memory>
#include <spdlog/logger.h>
#include <spdlog/common.h>
#include <spdlog/sinks/stdout_color_sinks.h> // iwyu: keep

module Elevate.Foundations.CoreLogger;

namespace
{
	std::shared_ptr<spdlog::logger> CreateSpdLogger()
	{
		auto spdlogger = spdlog::stdout_color_mt("ELEVATE");
		spdlogger->set_level(spdlog::level::trace);
		spdlogger->set_pattern("%^[%T] [%n] %v%$");
		return spdlogger;
	}
}

namespace Elevate
{
	Internal::LogImpl* CoreLogger::GetImpl()
	{
		static bool isDestroyed = false;
		if (isDestroyed)
		{
			return nullptr;
		}
		static Internal::LogImplGuard guard(CreateSpdLogger(), isDestroyed);
		return isDestroyed ? nullptr : &guard.Impl;
	}
}
