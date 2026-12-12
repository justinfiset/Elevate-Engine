module;

#include <cstddef>
#include <cstdint>
#include <stack>
#include <vector>

export module Elevate.Core.Profiling:Profiler;

import :ProfilerFrame;
import :ProfilerSample;

export namespace Elevate
{
	/**
	 * @brief Simple profiler class that allows you to profile code execution time.
	 * It uses a stack-based approach to allow for nested profiling samples.
	 * Each frame, you can call BeginFrame() and EndFrame() to mark the start and end of a frame,
	 * and within that frame, you can call BeginSample() and EndSample() to mark the start and end of a profiling sample.
	 * The profiler will automatically calculate the duration of each sample and store it in a ProfilerSample struct, which is then
	 * stored in a ProfilerFrame struct. The profiler also keeps track of the total time spent in each frame and stores it in the ProfilerFrame struct.
	 * The profiler maintains a history of the last MAX_FRAME_HISTORY frames, which can be accessed for analysis.
	 *
	 */
	class Profiler
	{
	private:
		static constexpr size_t MAX_FRAME_HISTORY = 300;

	public:
		static void BeginFrame();
		static void EndFrame();

		static void BeginSample(const char* name);
		static void EndSample();

		static const std::vector<ProfilerFrame>& GetFrames()
		{
			return m_Frames;
		}

		static size_t GetFrameCount()
		{
			return m_Frames.size();
		}

		static const ProfilerFrame* GetFrame(size_t index)
		{
			return &m_Frames.at(index);
		}

		static bool CanGetFrame()
		{
			return !m_Frames.empty();
		}

		static const ProfilerFrame* GetLastFrame()
		{
			if (m_Frames.empty())
			{
				return nullptr;
			}

			return &m_Frames.back();
		}

	private:
		static uint64_t m_FrameNumber;
		static ProfilerFrame m_CurrentFrame;
		static std::stack<ProfilerSample> m_SampleStack;
		static std::vector<ProfilerFrame> m_Frames;
	};

	/**
	 * @brief Simple structure used to automatically profile a scope. When the object is created,
	 *  it will call Profiler::BeginSample() and when it goes out of scope, it will call Profiler::EndSample().
	 */
	struct ProfileTimer
	{
		ProfileTimer(const char* name)
		{
			Profiler::BeginSample(name);
		}
		~ProfileTimer()
		{
			Profiler::EndSample();
		}
	};
}
