#include <cmath>
#include <cstddef>
#include <glm/glm.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "FirstPersonCamera.h"

// Core
import Elevate.Core.Application;
import Elevate.Core.Events.ApplicationEvent;
import Elevate.Core.Events.Event;
import Elevate.Core.Events.KeyEvent;
import Elevate.Core.Events.MouseEvent;
import Elevate.Core.Transform;
import Elevate.Core.Scene;
import Elevate.Foundations.Time;
// Input
import Elevate.Input;

namespace Sandbox
{
	void FirstPersonCamera::Init()
	{
		Elevate::Camera::Init();

		// The showcase gym is only a few dozen units across. The default
		// 1000-unit far plane spread four cascades over hundreds of metres and
		// made every shadow blocky.
		if (Elevate::CameraProjection* projection = GetProjection())
		{
			projection->SetFar(120.0f);
		}

		m_lastX = Elevate::Input::GetMouseX();
		m_lastY = Elevate::Input::GetMouseY();
	}

	void FirstPersonCamera::Update()
	{
		const Elevate::GamepadSnapshot gamepad = Elevate::Input::GetGamepad();
		if (gamepad.connected)
		{
			float lookX = gamepad.axes[static_cast<std::size_t>(Elevate::GamepadAxis::RightX)];
			float lookY = gamepad.axes[static_cast<std::size_t>(Elevate::GamepadAxis::RightY)];
			constexpr float deadZone = 0.15f;
			if (std::abs(lookX) < deadZone) lookX = 0.0f;
			if (std::abs(lookY) < deadZone) lookY = 0.0f;

			const float lookScale = m_gamepadLookSensitivity * Elevate::Time::GetDeltaTime();
			m_yaw -= lookX * lookScale;
			m_pitch -= lookY * lookScale;
			m_pitch = glm::clamp(m_pitch, -89.0f, 89.0f);
		}

		Elevate::Transform& transform = gameObject->GetTransform();

		glm::quat yawRotation =
			glm::angleAxis(
				glm::radians(m_yaw),
				glm::vec3(0.0f, 1.0f, 0.0f)
			);

		glm::quat pitchRotation =
			glm::angleAxis(
				glm::radians(m_pitch),
				glm::vec3(1.0f, 0.0f, 0.0f)
			);

		transform.SetRotationQuaternion(yawRotation * pitchRotation);
	}

	void FirstPersonCamera::Destroy()
	{
		m_mouseLookEnabled = false;
		Elevate::Input::SetCursorMode(Elevate::CursorMode::Normal);

		Elevate::Camera::Destroy();
	}

	void FirstPersonCamera::OnNotify(Elevate::Event& event)
	{
		if (auto* contextEvent = dynamic_cast<Elevate::GameContextEvent*>(&event))
		{
			if (contextEvent->GetNewState() != Elevate::GameContextState::Runtime)
			{
				m_mouseLookEnabled = false;
				Elevate::Input::SetCursorMode(Elevate::CursorMode::Normal);
			}
			return;
		}

		if (auto* keyEvent = dynamic_cast<Elevate::KeyPressedEvent*>(&event))
		{
			if (keyEvent->GetKeyCode() == Elevate::KeyCode::Escape)
			{
				m_mouseLookEnabled = false;
				Elevate::Input::SetCursorMode(Elevate::CursorMode::Normal);
			}
			return;
		}

		if (auto* mouseButtonEvent = dynamic_cast<Elevate::MouseButtonPressedEvent*>(&event))
		{
			if (mouseButtonEvent->GetMouseButton() == Elevate::MouseButton::Left
				&& Elevate::Application::GetGameState() == Elevate::GameContextState::Runtime
				&& !Elevate::Input::IsMouseCapturedByUI()
				&& !m_mouseLookEnabled)
			{
				m_mouseLookEnabled = true;
				m_lastX = Elevate::Input::GetMouseX();
				m_lastY = Elevate::Input::GetMouseY();
				Elevate::Input::SetCursorMode(Elevate::CursorMode::Locked);
			}
			return;
		}

		if (!m_mouseLookEnabled)
		{
			return;
		}

		auto* mouseEvent = dynamic_cast<Elevate::MouseMovedEvent*>(&event);
		if (!mouseEvent)
		{
			return;
		}

		const float x = mouseEvent->GetX();
		const float y = mouseEvent->GetY();

		const float xoffset = (x - m_lastX) * m_sensitivity;
		const float yoffset = (m_lastY - y) * m_sensitivity;

		m_lastX = x;
		m_lastY = y;

		m_yaw -= xoffset;
		m_pitch += yoffset;
		m_pitch = glm::clamp(m_pitch, -89.0f, 89.0f);
	}
}
