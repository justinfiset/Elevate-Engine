#pragma once

#include "Reflection.h"

// Core
import Elevate.Core.Events.Event;
import Elevate.Core.Scene;
// Renderer
import Elevate.Renderer.Camera;

namespace Sandbox
{
	class FirstPersonCamera : public Elevate::Camera
	{
	public:
		BEGIN_COMPONENT(FirstPersonCamera);
		DECLARE_BASE(Elevate::Camera);

		void Init() override;
		void Update() override;
		void Destroy() override;
		void OnNotify(Elevate::Event& event) override;

	private:
		float m_yaw = -90.0f;
		float m_pitch = 0.0f;
		float m_lastX = 0.0f;
		float m_lastY = 0.0f;
		bool m_mouseLookEnabled = false;

		float m_sensitivity = 0.2f;
		PROPERTY(m_sensitivity);

		// Degrees per second at full right-stick deflection
		float m_gamepadLookSensitivity = 240.0f;
		PROPERTY(m_gamepadLookSensitivity);

		// Radial dead zone for the look stick
		float m_gamepadLookDeadZone = 0.15f;
		PROPERTY(m_gamepadLookDeadZone);

		END_COMPONENT();
	};
}
