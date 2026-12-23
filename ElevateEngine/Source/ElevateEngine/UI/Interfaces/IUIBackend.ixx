module;

export module Elevate.UI.IUIBackend;

export import Elevate.Core.Window;
export import Elevate.Core.Events.Event;

export namespace Elevate::UI
{
	class IUIBackend
	{
	public:
		virtual ~IUIBackend() = default;

		virtual bool Initialize(Window& window) = 0;
		virtual void Shutdown() = 0;

		virtual void Update(float deltaTime) = 0;
		virtual void Render() = 0;

		virtual void OnResize(unsigned int width, unsigned int height) = 0;
		virtual bool OnEvent(Event& event) = 0;
	};
}
