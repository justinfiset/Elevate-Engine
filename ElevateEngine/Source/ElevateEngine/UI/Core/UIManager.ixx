module;

#include <memory>

export module Elevate.UI.Manager;

// Core
export import Elevate.Core.Window;
import Elevate.Core.Events.Event;
// UI
import Elevate.UI.IUIBackend;
import Elevate.UI.RmlUIBackend;

export namespace Elevate::UI
{
	class Manager
	{
	public:
		Manager() = default;

		~Manager()
		{
			Shutdown();
		}

		bool Init(Window& window)
		{
			if (m_initialized)
			{
				return true;
			}

			m_backend = std::make_unique<RmlUIBackend>();

			if (!m_backend->Initialize(window))
			{
				m_backend.reset();
				return false;
			}

			m_initialized = true;
			return true;
		}

		void Shutdown()
		{
			if (!m_initialized)
			{
				return;
			}

			m_backend->Shutdown();
			m_backend.reset();

			m_initialized = false;
		}

		void Update(float deltaTime)
		{
			if (!m_initialized)
			{
				return;
			}

			m_backend->Update(deltaTime);
		}

		void Render()
		{
			if (!m_initialized)
			{
				return;
			}

			m_backend->Render();
		}

		void OnResize(unsigned int width, unsigned int height)
		{
			if (!m_initialized)
			{
				return;
			}

			m_backend->OnResize(width, height);
		}

		bool OnEvent(Event& event)
		{
			return m_initialized && m_backend->OnEvent(event);
		}

		IUIBackend* GetBackend() const
		{
			return m_backend.get();
		}

	private:
		bool m_initialized = false;
		std::unique_ptr<IUIBackend> m_backend;
	};
}
