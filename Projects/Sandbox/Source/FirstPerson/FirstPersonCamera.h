#pragma once

#include "Reflection.h"

#include <glm/glm.hpp>

// Core
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Events.Event;
import Elevate.Core.Scene;
import Elevate.Foundations.Guid;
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
		void UpdateWeaponFollow();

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

		// Optional object (e.g. a weapon pivot) that smoothly follows the camera.
		Elevate::EEObjectPtr<Elevate::GameObject> m_follower;
		PROPERTY(m_follower);

		// Higher = snappier follow. 16 feels responsive for a light pistol (Glock-like).
		float m_followSpeed = 16.0f;
		PROPERTY(m_followSpeed);

		bool m_hasFollowerOffset = false;
		Elevate::Guid m_cachedFollowerGuid{};
		glm::vec3 m_followerPosOffset{0.0f};
		// Stored as (x, y, z, w) to avoid GLM quaternion header/module conflicts in this TU.
		glm::vec4 m_followerRotOffset{0.0f, 0.0f, 0.0f, 1.0f};
		glm::vec3 m_followerScaleOffset{1.0f};

		END_COMPONENT();
	};
}
