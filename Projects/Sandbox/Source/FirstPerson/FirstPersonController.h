#pragma once

#include <glm/glm.hpp>

#include "Reflection.h"

import Elevate.Core.Scene;

namespace Sandbox
{
	class FirstPersonController : public Elevate::Component
	{
	public:
		BEGIN_COMPONENT(FirstPersonController);

		void Init() override;
		void Update() override;

	private:
		float m_moveSpeed = 4.5f;
		PROPERTY(m_moveSpeed);

		float m_sprintMultiplier = 1.85f;
		PROPERTY(m_sprintMultiplier);

		float m_crouchSpeedMultiplier = 0.55f;
		PROPERTY(m_crouchSpeedMultiplier);

		float m_jumpSpeed = 7.0f;
		PROPERTY(m_jumpSpeed);

		float m_gravity = -18.0f;
		PROPERTY(m_gravity);

		float m_eyeHeight = 1.7f;
		PROPERTY(m_eyeHeight);

		float m_crouchEyeHeight = 1.1f;
		PROPERTY(m_crouchEyeHeight);

		// Larger = floatier start/stop. Smaller = snappier.
		float m_moveSmoothing = 0.07f;
		PROPERTY(m_moveSmoothing);

		float m_crouchSmoothing = 0.10f;
		PROPERTY(m_crouchSmoothing);

		bool m_isGrounded = true;
		bool m_isCrouching = false;

		glm::vec3 m_horizontalVelocity = glm::vec3(0.0f);
		float m_verticalVelocity = 0.0f;
		float m_currentEyeHeight = 1.7f;

		END_COMPONENT();
	};
}
