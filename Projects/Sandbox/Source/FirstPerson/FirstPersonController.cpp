#include "FirstPersonController.h"
#include "FirstPersonCamera.h"

#include <cmath>

// Core
import Elevate.Core.Transform;
import Elevate.Core.Scene;
import Elevate.Renderer.Models.Model;
// Foundations
import Elevate.Foundations.Time;
// Input
import Elevate.Input;
// Physics
import Elevate.Physics;
#ifdef EE_USES_WWISE
import Elevate.Audio.Object;
import Elevate.Audio.SoundEngine;
import Elevate.Audio.Wwise.WwiseEventAsset;
#endif

namespace Sandbox
{
	void FirstPersonController::Init()
	{
		m_horizontalVelocity = glm::vec3(0.0f);
		m_verticalVelocity = 0.0f;
		m_isGrounded = true;
		m_isCrouching = false;
		m_wasGamepadJumpDown = false;
		m_wasJumpHeld = false;
		m_currentEyeHeight = m_eyeHeight;
		m_headBobPhase = 0.0f;
		m_currentHeadBob = 0.0f;
		m_coyoteTimer = m_coyoteTime;
		m_jumpBufferTimer = 0.0f;
	}

	void FirstPersonController::Start()
	{
		if (gameObject)
		{
			const glm::vec3 initialPosition = gameObject->GetTransform().GetPosition();

			// GameObject::Create() zeroes the transform before the scene sets
			// the authored position. Never capture that transient value as the
			// recovery point.
			const bool saneInitialPosition = std::isfinite(initialPosition.x) && std::isfinite(initialPosition.y) && std::isfinite(initialPosition.z) &&
											 initialPosition.y > m_minY - 0.5f && initialPosition.y < 100.0f;

			if (saneInitialPosition)
			{
				m_spawnPosition = initialPosition;

				// Play always begins at the authored spawn, even if a previous
				// Play session ended while the controller was airborne.
				gameObject->GetTransform().SetPosition(m_spawnPosition);
			}

			// Init() only runs when components are created. Reset runtime state
			// on every Play so a retained jump velocity cannot launch the
			// player into the sky on the next session.
			m_horizontalVelocity = glm::vec3(0.0f);
			m_verticalVelocity = 0.0f;
			m_isGrounded = true;
			m_isCrouching = false;
			m_wasGamepadJumpDown = false;
			m_wasJumpHeld = false;
			m_currentEyeHeight = m_eyeHeight;
			m_headBobPhase = 0.0f;
			m_currentHeadBob = 0.0f;
			m_coyoteTimer = m_coyoteTime;
			m_jumpBufferTimer = 0.0f;
		}
	}

	void FirstPersonController::Update()
	{
		if (!gameObject)
		{
			return;
		}

		const bool keyboardInputEnabled = !Elevate::Input::IsTextInputActive();

		// The engine clamps to 0.25s; keep the character controller even
		// tighter so a hitch cannot turn into a huge fall impulse.
		const float deltaTime = glm::min(Elevate::Time::GetDeltaTime(), 0.05f);
		if (deltaTime <= 0.0f)
		{
			return;
		}

		Elevate::Transform& bodyTransform = gameObject->GetTransform();

		// The camera lives on a child object so its pitch/yaw never rotate the
		// capsule body. Movement direction still follows the camera.
		Elevate::Transform* viewTransform = &bodyTransform;
		Elevate::Transform* visualTransform = nullptr;
		FirstPersonCamera* viewCamera = nullptr;
		for (const auto& child : gameObject->GetChilds())
		{
			if (!child)
			{
				continue;
			}

			if (auto* camera = child->GetComponent<FirstPersonCamera>())
			{
				viewCamera = camera;
				viewTransform = &child->GetTransform();
			}
			else if (child->GetComponent<Elevate::Model>())
			{
				visualTransform = &child->GetTransform();
			}
		}

		// Capture the authored local heights after the loop so the base belongs
		// to the transforms actually selected (the last model child wins).
		// Update() layers crouch/bob on top of these instead of replacing them.
		if (viewTransform != &bodyTransform && !m_hasViewBaseY)
		{
			m_viewBaseY = viewTransform->GetPosition().y;
			m_hasViewBaseY = true;
		}
		if (visualTransform && !m_hasVisualBaseY)
		{
			m_visualBaseY = visualTransform->GetPosition().y;
			m_hasVisualBaseY = true;
		}

		// Eased ADS blend from the camera, used to slow movement smoothly.
		const float aimBlend = viewCamera ? glm::clamp(viewCamera->GetAimBlend(), 0.0f, 1.0f) : 0.0f;

		const Elevate::GamepadSnapshot gamepad = Elevate::Input::GetGamepad();

		glm::vec2 moveInput(0.0f);
		if (keyboardInputEnabled && Elevate::Input::IsKeyPressed(Elevate::KeyCode::W))
			moveInput.y += 1.0f;
		if (keyboardInputEnabled && Elevate::Input::IsKeyPressed(Elevate::KeyCode::S))
			moveInput.y -= 1.0f;
		if (keyboardInputEnabled && Elevate::Input::IsKeyPressed(Elevate::KeyCode::D))
			moveInput.x += 1.0f;
		if (keyboardInputEnabled && Elevate::Input::IsKeyPressed(Elevate::KeyCode::A))
			moveInput.x -= 1.0f;
		if (gamepad.connected)
		{
			const glm::vec2 stick = gamepad.GetStick(Elevate::GamepadAxis::LeftX, Elevate::GamepadAxis::LeftY, m_analogDeadZone);
			// Stick Y is negative when pushed forward
			moveInput.x += stick.x;
			moveInput.y -= stick.y;
		}

		const float inputMagnitude = glm::min(glm::length(moveInput), 1.0f);

		glm::vec3 moveDirection(0.0f);
		if (inputMagnitude > 0.0001f)
		{
			glm::vec3 forward = viewTransform->GetForward();
			forward.y = 0.0f;
			if (glm::length(forward) > 0.0001f)
			{
				forward = glm::normalize(forward);
			}

			glm::vec3 right = viewTransform->GetRight();
			right.y = 0.0f;
			if (glm::length(right) > 0.0001f)
			{
				right = glm::normalize(right);
			}

			glm::vec3 direction = forward * moveInput.y + right * moveInput.x;
			if (glm::length(direction) > 0.0001f)
			{
				direction = glm::normalize(direction);
			}

			moveDirection = direction * inputMagnitude;
		}

		m_isCrouching = (keyboardInputEnabled && Elevate::Input::IsKeyPressed(Elevate::KeyCode::C)) ||
						(keyboardInputEnabled && Elevate::Input::IsKeyPressed(Elevate::KeyCode::LeftControl)) ||
						(keyboardInputEnabled && Elevate::Input::IsKeyPressed(Elevate::KeyCode::RightControl)) ||
						(gamepad.connected && gamepad.buttons[static_cast<std::size_t>(Elevate::GamepadButton::B)]);

		const bool sprinting = !m_isCrouching && ((keyboardInputEnabled && Elevate::Input::IsKeyPressed(Elevate::KeyCode::LeftShift)) ||
													 (keyboardInputEnabled && Elevate::Input::IsKeyPressed(Elevate::KeyCode::RightShift)) ||
													 (gamepad.connected && gamepad.buttons[static_cast<std::size_t>(Elevate::GamepadButton::LeftThumb)]));

		float speed = m_moveSpeed;
		if (m_isCrouching)
		{
			speed *= m_crouchSpeedMultiplier;
		}
		else if (sprinting)
		{
			// Fade the sprint bonus out while aiming instead of cutting it off.
			speed *= glm::mix(m_sprintMultiplier, 1.0f, aimBlend);
		}

		speed *= glm::mix(1.0f, m_aimSpeedMultiplier, aimBlend);

		const bool hasMoveInput = glm::dot(moveDirection, moveDirection) > 0.0001f;
		const glm::vec3 targetVelocity = moveDirection * speed;

		// Ground movement is responsive and stops quickly. Air movement keeps
		// the velocity from the jump, with only gentle steering and almost no
		// drag; applying ground friction in mid-air is what makes jumps feel
		// like the character suddenly loses its momentum.
		float smoothingTime = m_moveSmoothing;
		if (!m_isGrounded)
		{
			smoothingTime = hasMoveInput ? m_airMoveSmoothing : m_airFrictionTime;
		}
		else if (!hasMoveInput)
		{
			smoothingTime = m_groundFrictionTime;
		}

		const float moveBlend = 1.0f - glm::exp(-deltaTime / glm::max(smoothingTime, 0.001f));

		m_horizontalVelocity = glm::mix(m_horizontalVelocity, targetVelocity, moveBlend);

		glm::vec3 position = bodyTransform.GetPosition();

		// Keep the character inside the showcase gym instead of teleporting
		// to the origin when a query returns an unexpected value.
		auto sanitizePosition = [&](glm::vec3& value)
		{
			const bool finite = std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);

			if (!finite)
			{
				value = m_spawnPosition;
				return;
			}

			value.x = glm::clamp(value.x, -50.0f, 50.0f);
			value.z = glm::clamp(value.z, -50.0f, 50.0f);
			value.y = glm::clamp(value.y, -50.0f, 50.0f);
		};

		sanitizePosition(position);

		const float targetEyeHeight = m_isCrouching ? m_crouchEyeHeight : m_eyeHeight;
		const float heightBlend = 1.0f - glm::exp(-deltaTime / glm::max(m_crouchSmoothing, 0.001f));

		m_currentEyeHeight = glm::mix(m_currentEyeHeight, targetEyeHeight, heightBlend);

		// Forgive jumps just after leaving an edge and just before landing.
		// Requiring m_isGrounded on the exact press frame is what makes a game
		// feel like it is ignoring the jump button.
		m_coyoteTimer = m_isGrounded ? m_coyoteTime : glm::max(0.0f, m_coyoteTimer - deltaTime);

		const bool gamepadJumpDown = gamepad.connected && gamepad.buttons[static_cast<std::size_t>(Elevate::GamepadButton::A)];
		const bool gamepadJumpPressed = gamepadJumpDown && !m_wasGamepadJumpDown;
		const bool keyboardJumpHeld =
			keyboardInputEnabled && (Elevate::Input::IsKeyDown(Elevate::KeyCode::Space) || Elevate::Input::IsKeyPressed(Elevate::KeyCode::Space));
		const bool jumpHeld = keyboardJumpHeld || gamepadJumpDown;
		const bool jumpDown = (keyboardInputEnabled && Elevate::Input::IsKeyDown(Elevate::KeyCode::Space)) || gamepadJumpPressed;
		const bool jumpReleased = m_wasJumpHeld && !jumpHeld;
		if (!m_isCrouching && jumpDown)
		{
			m_jumpBufferTimer = m_jumpBufferTime;
		}
		else
		{
			m_jumpBufferTimer = glm::max(0.0f, m_jumpBufferTimer - deltaTime);
		}

		if (!m_isCrouching && m_jumpBufferTimer > 0.0f && m_coyoteTimer > 0.0f)
		{
			m_verticalVelocity = m_jumpSpeed;
			m_isGrounded = false;
			m_coyoteTimer = 0.0f;
			m_jumpBufferTimer = 0.0f;
		}

		// Variable jump height: a short tap cuts the ascent, a held Space keeps
		// the full arc.
		if (jumpReleased && m_verticalVelocity > 0.0f)
		{
			m_verticalVelocity *= m_jumpCutMultiplier;
		}

		const Elevate::IPhysicsRigidbody* selfRigidbody = gameObject->GetComponent<Elevate::Rigidbody>();

		auto sweepCapsule = [&](const glm::vec3& rootPosition, const glm::vec3& direction, float distance, Elevate::PhysicsHit& hit,
								const Elevate::IPhysicsRigidbody* ignoredBody = nullptr, const Elevate::IPhysicsRigidbody* ignoredBody2 = nullptr,
								float minNormalY = -2.0f, float maxNormalY = 2.0f)
		{
			const bool didHit =
				Elevate::PhysicsSystem::Get().SweepCapsule(rootPosition + glm::vec3(0.0f, GetCapsuleCenterY(), 0.0f), glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
					m_capsuleRadius, m_capsuleHalfHeight, direction, distance, hit, selfRigidbody, ignoredBody, ignoredBody2, minNormalY, maxNormalY);

			if (didHit)
			{
				hit.distance = std::isfinite(hit.distance) ? glm::clamp(hit.distance, 0.0f, distance) : 0.0f;
			}

			return didHit;
		};

		const glm::vec3 horizontalDelta = m_horizontalVelocity * deltaTime;
		const float horizontalDistance = glm::length(horizontalDelta);
		const float maxSlopeCos = glm::cos(glm::radians(glm::clamp(m_maxSlopeAngle, 0.0f, 89.0f)));

		// Bodies hit by the horizontal sweeps are excluded from the following
		// ground/slide sweeps. Otherwise a wall beside the capsule can be
		// reported as a non-walkable ground hit and make it flicker vertically.
		const Elevate::IPhysicsRigidbody* blockedBody = nullptr;
		const Elevate::IPhysicsRigidbody* blockedBody2 = nullptr;

		if (horizontalDistance > 0.0001f)
		{
			const glm::vec3 direction = horizontalDelta / horizontalDistance;

			// Lift the sweep above the floor. A capsule resting exactly on the
			// ground otherwise produces a floor hit that can mask walls and
			// cancel horizontal movement while grounded.
			glm::vec3 sweepOrigin = position;
			sweepOrigin.y += m_isGrounded ? m_skinWidth + m_groundSnapDistance : m_skinWidth;

			Elevate::PhysicsHit hit;
			const bool hitWall = sweepCapsule(sweepOrigin, direction, horizontalDistance, hit) && hit.normal.y < maxSlopeCos;

			if (hitWall)
			{
				blockedBody = hit.rigidbody;

				// Stop short of the surface by skinWidth. Applying another
				// normal offset here made the capsule oscillate between the
				// wall and the offset every frame.
				const float allowedDistance = glm::max(0.0f, hit.distance - m_skinWidth);
				position += direction * allowedDistance;

				const float intoWall = glm::dot(m_horizontalVelocity, hit.normal);
				if (intoWall < 0.0f)
				{
					m_horizontalVelocity -= hit.normal * intoWall;
				}

				// Retry the unused part of the frame along the wall tangent.
				// Without this, holding W into a wall and adding A/D produces a
				// zero-distance first hit every frame and no visible movement.
				const float remainingDistance = glm::max(0.0f, horizontalDistance - allowedDistance);
				const glm::vec3 slideDelta = horizontalDelta - hit.normal * glm::dot(horizontalDelta, hit.normal);
				const float slideDistance = glm::length(slideDelta);

				if (remainingDistance > 0.0001f && slideDistance > 0.0001f)
				{
					const glm::vec3 slideDirection = slideDelta / slideDistance;
					const float maxSlideDistance = glm::min(slideDistance, remainingDistance);

					Elevate::PhysicsHit slideHit;
					glm::vec3 slideOrigin = position + hit.normal * m_skinWidth;

					// Keep the slide query at the same lifted height as the
					// wall sweep. Otherwise the capsule's bottom touches the
					// floor, the floor becomes the closest hit, and the
					// tangential movement is cancelled every frame.
					slideOrigin.y = sweepOrigin.y;

					const bool slideBlocked =
						sweepCapsule(slideOrigin, slideDirection, maxSlideDistance, slideHit, blockedBody) && slideHit.normal.y < maxSlopeCos;

					if (slideBlocked)
					{
						blockedBody2 = slideHit.rigidbody;
						position += slideDirection * glm::max(0.0f, slideHit.distance - m_skinWidth);
					}
					else
					{
						position += slideDirection * maxSlideDistance;
					}
				}
			}
			else
			{
				// No wall, or the sweep only touched walkable floor/slope.
				// Ground snapping handles that surface; it must not cancel
				// horizontal movement while the capsule is resting on it.
				position += horizontalDelta;
			}
		}

		bool resolvedGround = false;

		if (m_verticalVelocity <= 0.0f)
		{
			if (m_isGrounded)
			{
				// Keep a small downward probe active so slopes and step-downs
				// are followed instead of leaving the capsule floating.
				m_verticalVelocity = m_gravity * deltaTime;
			}
			else
			{
				m_verticalVelocity += m_gravity * m_fallGravityMultiplier * deltaTime;
			}

			m_verticalVelocity = glm::max(m_verticalVelocity, -50.0f);

			const float fallDistance = glm::max(0.0f, -m_verticalVelocity * deltaTime);
			const float probeDistance = fallDistance + m_skinWidth + (m_isGrounded ? m_groundSnapDistance : 0.0f);

			Elevate::PhysicsHit hit;
			if (sweepCapsule(position, glm::vec3(0.0f, -1.0f, 0.0f), probeDistance, hit, blockedBody, blockedBody2, maxSlopeCos))
			{
				// The sweep already measured the exact free distance to the
				// surface. Using that avoids relying on Jolt's contact point,
				// which can be the deepest penetration point when the capsule
				// starts touching the floor.
				position.y -= hit.distance;
				m_verticalVelocity = 0.0f;
				m_isGrounded = true;
				resolvedGround = true;
			}

			if (!resolvedGround)
			{
				position.y -= fallDistance;
				m_isGrounded = false;
			}
		}
		else
		{
			m_verticalVelocity += m_gravity * deltaTime;
			const float riseDistance = glm::max(0.0f, m_verticalVelocity * deltaTime);

			if (riseDistance > 0.0001f)
			{
				Elevate::PhysicsHit hit;
				if (sweepCapsule(position, glm::vec3(0.0f, 1.0f, 0.0f), riseDistance + m_skinWidth, hit, blockedBody, blockedBody2, -2.0f, -maxSlopeCos))
				{
					// Only a ceiling normal can stop the jump. Without the
					// upper normal bound, a nearby wall contact is reported as
					// a zero-distance hit and cancels the upward motion.
					position.y += glm::max(0.0f, hit.distance - m_skinWidth);
					m_verticalVelocity = 0.0f;
				}
				else
				{
					position.y += riseDistance;
				}
			}

			m_isGrounded = false;
		}

		// Falling off the terrain is allowed; only recover once the player has
		// dropped well below the level. This keeps a bad physics result bounded
		// without acting like an invisible floor at the spawn height.
		if (position.y < m_fallResetY)
		{
			position = m_spawnPosition;
			m_horizontalVelocity = glm::vec3(0.0f);
			m_verticalVelocity = 0.0f;
			m_isGrounded = true;
			m_isCrouching = false;
			m_currentEyeHeight = m_eyeHeight;
			m_headBobPhase = 0.0f;
			m_currentHeadBob = 0.0f;
			m_coyoteTimer = m_coyoteTime;
			m_jumpBufferTimer = 0.0f;
		}

		sanitizePosition(position);

		bodyTransform.SetPosition(position);

		// Advance stride / head-bob phase and trigger footsteps at the bottom of each step.
		const float horizontalSpeed = glm::length(glm::vec2(m_horizontalVelocity.x, m_horizontalVelocity.z));
		const float movementAmount = glm::clamp(horizontalSpeed / glm::max(speed, 0.001f), 0.0f, 1.0f);
		const bool bobbing = m_isGrounded && movementAmount > 0.02f;
		const float cyclesPerSecond = m_isCrouching ? 1.15f : (sprinting ? 2.25f : 1.75f);

		if (bobbing)
		{
			constexpr float kTwoPi = 6.28318530718f;
			constexpr float kStepPhase1 = 1.57079632679f; // pi / 2
			constexpr float kStepPhase2 = 4.71238898038f; // 3 * pi / 2

			const float prevPhase = m_headBobPhase;
			const float rawNextPhase = prevPhase + deltaTime * cyclesPerSecond * kTwoPi;
			const float wrappedNextPhase = std::fmod(rawNextPhase, kTwoPi);

			const auto crossedThreshold = [&](float threshold) -> bool
			{
				if (rawNextPhase >= kTwoPi)
				{
					return prevPhase < threshold || wrappedNextPhase >= threshold;
				}
				return prevPhase < threshold && rawNextPhase >= threshold;
			};

			if (horizontalSpeed > 0.25f && (crossedThreshold(kStepPhase1) || crossedThreshold(kStepPhase2)))
			{
#ifdef EE_USES_WWISE
				if (auto footstep = m_footstepEvent.ToShared(); footstep && footstep->IsValid())
				{
					auto* emitter = static_cast<Elevate::IAudioObject*>(gameObject);
					if (footstep->GetEventId() != 0)
					{
						Elevate::SoundEngine::PostEvent(footstep->GetEventId(), emitter);
					}
					else
					{
						Elevate::SoundEngine::PostEvent(footstep->GetEventName().c_str(), emitter);
					}
				}
#endif
			}

			m_headBobPhase = wrappedNextPhase;
		}

		// Apply the same local offset to the camera and visible capsule. This
		// keeps them aligned during bob and crouching while the root collider
		// remains fixed for stable movement and jump resolution.
		if (viewTransform != &bodyTransform)
		{
			const float bobAmplitude = m_isCrouching ? 0.012f : (sprinting ? 0.035f : 0.024f);
			const float targetHeadBob = bobbing ? glm::cos(m_headBobPhase * 2.0f) * bobAmplitude * movementAmount : 0.0f;
			const float bobBlend = 1.0f - glm::exp(-deltaTime / (bobbing ? 0.075f : 0.12f));
			m_currentHeadBob = glm::mix(m_currentHeadBob, targetHeadBob, bobBlend);

			const float viewOffset = (m_currentEyeHeight - m_eyeHeight) + m_currentHeadBob;
			const float viewBaseY = m_hasViewBaseY ? m_viewBaseY : 0.0f;
			glm::vec3 cameraLocalPosition = viewTransform->GetPosition();
			cameraLocalPosition.y = viewBaseY + viewOffset;
			viewTransform->SetPosition(cameraLocalPosition);

			if (visualTransform)
			{
				const float visualBaseY = m_hasVisualBaseY ? m_visualBaseY : 0.0f;
				glm::vec3 visualLocalPosition = visualTransform->GetPosition();
				visualLocalPosition.y = visualBaseY + viewOffset;
				visualTransform->SetPosition(visualLocalPosition);
			}
		}

		m_wasGamepadJumpDown = gamepadJumpDown;
		m_wasJumpHeld = jumpHeld;
	}
}
