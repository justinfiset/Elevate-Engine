#pragma once

#include <glm/glm.hpp>

#include "Reflection.h"

import Elevate.Core.Scene;
import Elevate.Core.Objects.ObjectPtr;
#ifdef EE_USES_WWISE
import Elevate.Audio.Wwise.WwiseEventAsset;
#endif

namespace Sandbox
{
	class FirstPersonController : public Elevate::Component
	{
	public:
		BEGIN_COMPONENT(FirstPersonController);

		void Init() override;
		void Start() override;
		void Update() override;

		float GetCapsuleRadius() const
		{
			return m_capsuleRadius;
		}
		float GetCapsuleHalfHeight() const
		{
			return m_capsuleHalfHeight;
		}
		float GetCapsuleCenterY() const
		{
			return -(m_capsuleHalfHeight + m_capsuleRadius);
		}

	private:
		float m_moveSpeed = 4.5f;
		PROPERTY(m_moveSpeed);

		float m_sprintMultiplier = 1.85f;
		PROPERTY(m_sprintMultiplier);

		float m_crouchSpeedMultiplier = 0.55f;
		PROPERTY(m_crouchSpeedMultiplier);

		// Movement speed multiplier while fully aimed down sights.
		float m_aimSpeedMultiplier = 0.45f;
		PROPERTY(m_aimSpeedMultiplier);

		float m_jumpSpeed = 7.0f;
		PROPERTY(m_jumpSpeed);

		float m_gravity = -18.0f;
		PROPERTY(m_gravity);

		// Snappier arcade falls without changing the jump apex.
		float m_fallGravityMultiplier = 1.35f;
		PROPERTY(m_fallGravityMultiplier);

		float m_coyoteTime = 0.12f;
		PROPERTY(m_coyoteTime);

		float m_jumpBufferTime = 0.12f;
		PROPERTY(m_jumpBufferTime);

		float m_jumpCutMultiplier = 0.5f;
		PROPERTY(m_jumpCutMultiplier);

		float m_eyeHeight = 1.7f;
		PROPERTY(m_eyeHeight);

		float m_crouchEyeHeight = 1.1f;
		PROPERTY(m_crouchEyeHeight);

		// Larger = floatier start/stop. Smaller = snappier.
		float m_moveSmoothing = 0.07f;
		PROPERTY(m_moveSmoothing);

		// Radial dead zone for the movement stick.
		float m_analogDeadZone = 0.15f;
		PROPERTY(m_analogDeadZone);

		// Ground stops quickly; air keeps momentum and only steers gently.
		float m_groundFrictionTime = 0.05f;
		PROPERTY(m_groundFrictionTime);

		float m_airMoveSmoothing = 0.22f;
		PROPERTY(m_airMoveSmoothing);

		float m_airFrictionTime = 1.5f;
		PROPERTY(m_airFrictionTime);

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

		// Let the player fall below the level, then recover at the authored spawn.
		float m_fallResetY = -20.0f;
		PROPERTY(m_fallResetY);

		float m_groundSnapDistance = 0.12f;
		PROPERTY(m_groundSnapDistance);

		float m_maxSlopeAngle = 45.0f;
		PROPERTY(m_maxSlopeAngle);

#ifdef EE_USES_WWISE
		// Wwise event posted on each footstep while moving on the ground.
		Elevate::EEObjectPtr<Elevate::WwiseEventAsset> m_footstepEvent{nullptr};
		PROPERTY(m_footstepEvent);
#endif

		bool m_isGrounded = true;
		bool m_isCrouching = false;
		bool m_wasGamepadJumpDown = false;
		bool m_wasJumpHeld = false;

		glm::vec3 m_horizontalVelocity = glm::vec3(0.0f);
		float m_verticalVelocity = 0.0f;
		float m_currentEyeHeight = 1.7f;
		float m_headBobPhase = 0.0f;
		float m_currentHeadBob = 0.0f;
		float m_coyoteTimer = 0.0f;
		float m_jumpBufferTimer = 0.0f;

		glm::vec3 m_spawnPosition = {0.0f, 1.8f, 0.0f};

		// Authored local Y of the camera/visual children. The controller only
		// layers crouch/head-bob offsets on top so the saved view (and the
		// weapon following it) keeps the editor's height.
		float m_viewBaseY = 0.0f;
		float m_visualBaseY = 0.0f;
		bool m_hasViewBaseY = false;
		bool m_hasVisualBaseY = false;

		END_COMPONENT();
	};
}
