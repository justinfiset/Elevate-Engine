#include "FirstPersonController.h"
#include "FirstPersonCamera.h"

// Core
import Elevate.Core.Application;
import Elevate.Core.Transform;
import Elevate.Core.Scene;
// Foundations
import Elevate.Foundations.Time;
// Input
import Elevate.Input;

namespace Sandbox
{
	void FirstPersonController::Init()
	{
		m_horizontalVelocity = glm::vec3(0.0f);
		m_verticalVelocity = 0.0f;
		m_isGrounded = true;
		m_isCrouching = false;
		m_currentEyeHeight = m_eyeHeight;
	}

	void FirstPersonController::Update()
	{
		if (!gameObject)
		{
			return;
		}

		if (Elevate::Application::GetGameState() != Elevate::GameContextState::Runtime)
		{
			return;
		}

		if (Elevate::Input::GetCursorMode() != Elevate::CursorMode::Locked)
		{
			return;
		}

		const float deltaTime = Elevate::Time::GetDeltaTime();
		if (deltaTime <= 0.0f)
		{
			return;
		}

		Elevate::Transform& bodyTransform = gameObject->GetTransform();

		// The camera lives on a child object so its pitch/yaw never rotate the
		// capsule body. Movement direction still follows the camera.
		Elevate::Transform* viewTransform = &bodyTransform;
		for (const auto& child : gameObject->GetChilds())
		{
			if (child && child->GetComponent<FirstPersonCamera>())
			{
				viewTransform = &child->GetTransform();
				break;
			}
		}

		float forwardAxis = 0.0f;
		if (Elevate::Input::IsKeyPressed(Elevate::KeyCode::W)) forwardAxis += 1.0f;
		if (Elevate::Input::IsKeyPressed(Elevate::KeyCode::S)) forwardAxis -= 1.0f;

		float rightAxis = 0.0f;
		if (Elevate::Input::IsKeyPressed(Elevate::KeyCode::D)) rightAxis += 1.0f;
		if (Elevate::Input::IsKeyPressed(Elevate::KeyCode::A)) rightAxis -= 1.0f;

		glm::vec3 moveDirection(0.0f);
		if (forwardAxis != 0.0f || rightAxis != 0.0f)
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

			// Normalize before applying speed, otherwise diagonal input is
			// sqrt(2) faster than straight input.
			moveDirection = glm::normalize(forward * forwardAxis + right * rightAxis);
		}

		m_isCrouching =
			Elevate::Input::IsKeyPressed(Elevate::KeyCode::C)
			|| Elevate::Input::IsKeyPressed(Elevate::KeyCode::LeftControl)
			|| Elevate::Input::IsKeyPressed(Elevate::KeyCode::RightControl);

		const bool sprinting =
			!m_isCrouching
			&& (Elevate::Input::IsKeyPressed(Elevate::KeyCode::LeftShift)
				|| Elevate::Input::IsKeyPressed(Elevate::KeyCode::RightShift));

		float speed = m_moveSpeed;
		if (m_isCrouching)
		{
			speed *= m_crouchSpeedMultiplier;
		}
		else if (sprinting)
		{
			speed *= m_sprintMultiplier;
		}

		const glm::vec3 targetVelocity = moveDirection * speed;
		const float moveBlend =
			1.0f - glm::exp(-deltaTime / glm::max(m_moveSmoothing, 0.001f));

		m_horizontalVelocity = glm::mix(m_horizontalVelocity, targetVelocity, moveBlend);

		glm::vec3 position = bodyTransform.GetPosition();
		position += m_horizontalVelocity * deltaTime;

		const float targetEyeHeight = m_isCrouching ? m_crouchEyeHeight : m_eyeHeight;
		const float heightBlend =
			1.0f - glm::exp(-deltaTime / glm::max(m_crouchSmoothing, 0.001f));

		m_currentEyeHeight = glm::mix(m_currentEyeHeight, targetEyeHeight, heightBlend);

		// IsKeyDown is the one-frame press edge in the current input buffer.
		if (!m_isCrouching
			&& Elevate::Input::IsKeyDown(Elevate::KeyCode::Space)
			&& m_isGrounded)
		{
			m_verticalVelocity = m_jumpSpeed;
			m_isGrounded = false;
		}

		if (m_isGrounded)
		{
			m_verticalVelocity = 0.0f;
			position.y = glm::mix(position.y, m_currentEyeHeight, heightBlend);
			if (position.y < m_currentEyeHeight)
			{
				position.y = m_currentEyeHeight;
			}
		}
		else
		{
			m_verticalVelocity += m_gravity * deltaTime;
			position.y += m_verticalVelocity * deltaTime;

			if (position.y <= m_currentEyeHeight)
			{
				position.y = m_currentEyeHeight;
				m_verticalVelocity = 0.0f;
				m_isGrounded = true;
			}
		}

		bodyTransform.SetPosition(position);
	}
}
