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
		void Start() override;
		void Update() override;

		float GetCapsuleRadius() const { return m_capsuleRadius; }
		float GetCapsuleHalfHeight() const { return m_capsuleHalfHeight; }
		float GetCapsuleCenterY() const { return -(m_capsuleHalfHeight + m_capsuleRadius); }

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

		float m_capsuleRadius = 0.35f;
		PROPERTY(m_capsuleRadius);

		float m_capsuleHalfHeight = 0.5f;
		PROPERTY(m_capsuleHalfHeight);

		float m_skinWidth = 0.02f;
		PROPERTY(m_skinWidth);

		// Floor top (0.1) plus the capsule height (1.7) for this demo scene.
		float m_minY = 1.8f;
		PROPERTY(m_minY);

		float m_groundSnapDistance = 0.12f;
		PROPERTY(m_groundSnapDistance);

		float m_maxSlopeAngle = 45.0f;
		PROPERTY(m_maxSlopeAngle);

		bool m_isGrounded = true;
		bool m_isCrouching = false;

		glm::vec3 m_horizontalVelocity = glm::vec3(0.0f);
		float m_verticalVelocity = 0.0f;
		float m_currentEyeHeight = 1.7f;

		glm::vec3 m_spawnPosition = { 0.0f, 1.8f, 0.0f };

		END_COMPONENT();
	};
}
