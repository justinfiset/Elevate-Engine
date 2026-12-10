#include <cmath>
#include <cstddef>
#include <algorithm>

#include <glm/glm.hpp>

#include "FirstPersonCamera.h"

// Core
import Elevate.Core.Application;
import Elevate.Core.Events.ApplicationEvent;
import Elevate.Core.Events.Event;
import Elevate.Core.Events.KeyEvent;
import Elevate.Core.Events.MouseEvent;
import Elevate.Core.Transform;
import Elevate.Core.Scene;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Foundations.Time;
import Elevate.Foundations.Guid;
// Input
import Elevate.Input;

namespace Sandbox
{
	namespace
	{
		using Quat = glm::quat;

		Quat MakeQuat(float w, float x, float y, float z)
		{
			Quat q = Quat(1.0f, 0.0f, 0.0f, 0.0f);
			q.w = w;
			q.x = x;
			q.y = y;
			q.z = z;
			return q;
		}

		Quat NormalizeQuat(const Quat& q)
		{
			const float len = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
			if (len <= 0.000001f)
			{
				return MakeQuat(1.0f, 0.0f, 0.0f, 0.0f);
			}
			return MakeQuat(q.w / len, q.x / len, q.y / len, q.z / len);
		}

		Quat QuatFromEulerDegrees(const glm::vec3& eulerDegrees)
		{
			const glm::vec3 radians = glm::radians(eulerDegrees);
			const float cx = std::cos(radians.x * 0.5f);
			const float sx = std::sin(radians.x * 0.5f);
			const float cy = std::cos(radians.y * 0.5f);
			const float sy = std::sin(radians.y * 0.5f);
			const float cz = std::cos(radians.z * 0.5f);
			const float sz = std::sin(radians.z * 0.5f);

			return NormalizeQuat(MakeQuat(cx * cy * cz + sx * sy * sz, sx * cy * cz - cx * sy * sz, cx * sy * cz + sx * cy * sz, cx * cy * sz - sx * sy * cz));
		}

		Quat QuatMul(const Quat& a, const Quat& b)
		{
			return MakeQuat(a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
				a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w);
		}

		Quat QuatInverseUnit(const Quat& q)
		{
			// Conjugate for unit quaternions.
			return MakeQuat(q.w, -q.x, -q.y, -q.z);
		}

		glm::vec3 QuatRotate(const Quat& q, const glm::vec3& v)
		{
			const glm::vec3 qv(q.x, q.y, q.z);
			const glm::vec3 t = 2.0f * glm::cross(qv, v);
			return v + q.w * t + glm::cross(qv, t);
		}

		glm::vec4 PackQuat(const Quat& q)
		{
			return glm::vec4(q.x, q.y, q.z, q.w);
		}

		Quat UnpackQuat(const glm::vec4& v)
		{
			return NormalizeQuat(MakeQuat(v.w, v.x, v.y, v.z));
		}

		Quat NlerpQuat(Quat a, Quat b, float t)
		{
			a = NormalizeQuat(a);
			b = NormalizeQuat(b);
			const float dot = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
			if (dot < 0.0f)
			{
				b = MakeQuat(-b.w, -b.x, -b.y, -b.z);
			}

			return NormalizeQuat(MakeQuat(a.w + (b.w - a.w) * t, a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t));
		}
	}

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
		m_hasFollowerOffset = false;
		m_cachedFollowerGuid = Elevate::Guid{};
	}

	void FirstPersonCamera::Update()
	{
		const Elevate::GamepadSnapshot gamepad = Elevate::Input::GetGamepad();
		if (gamepad.connected)
		{
			const glm::vec2 look = gamepad.GetStick(Elevate::GamepadAxis::RightX, Elevate::GamepadAxis::RightY, m_gamepadLookDeadZone);

			const float lookScale = m_gamepadLookSensitivity * Elevate::Time::GetDeltaTime();
			m_yaw -= look.x * lookScale;
			m_pitch -= look.y * lookScale;
			m_pitch = glm::clamp(m_pitch, -89.0f, 89.0f);
		}

		Elevate::Transform& transform = gameObject->GetTransform();

		const Quat yawRotation = QuatFromEulerDegrees(glm::vec3(0.0f, m_yaw, 0.0f));
		const Quat pitchRotation = QuatFromEulerDegrees(glm::vec3(m_pitch, 0.0f, 0.0f));
		transform.SetRotationQuat(NormalizeQuat(QuatMul(yawRotation, pitchRotation)));

		UpdateWeaponFollow();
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
			if (mouseButtonEvent->GetMouseButton() == Elevate::MouseButton::Left &&
				Elevate::Application::GetGameState() == Elevate::GameContextState::Runtime && !Elevate::Input::IsMouseCapturedByUI() && !m_mouseLookEnabled)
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

	void FirstPersonCamera::UpdateWeaponFollow()
	{
		if (!gameObject)
		{
			return;
		}

		std::shared_ptr<Elevate::GameObject> follower = m_follower.ToShared();
		if (!follower)
		{
			m_hasFollowerOffset = false;
			m_cachedFollowerGuid = Elevate::Guid{};
			return;
		}

		// Avoid self-follow / invalid refs / cross-scene stale refs (play-mode snapshots).
		// Never clear m_follower here: it is a serialized user reference.
		if (follower.get() == gameObject)
		{
			m_hasFollowerOffset = false;
			m_cachedFollowerGuid = Elevate::Guid{};
			return;
		}

		const bool bothHaveScene = follower->GetScene() != nullptr && gameObject->GetScene() != nullptr;
		if (bothHaveScene && follower->GetScene() != gameObject->GetScene())
		{
			m_hasFollowerOffset = false;
			m_cachedFollowerGuid = Elevate::Guid{};
			return;
		}

		Elevate::Transform& camTransform = gameObject->GetTransform();
		const Quat camRot = NormalizeQuat(camTransform.GetRotationQuat());
		const glm::vec3 camPos = camTransform.GetPosition();

		Elevate::Transform& followerTransform = follower->GetTransform();

		// Capture the authored offset once (in camera-local space) so the
		// weapon keeps its hand-tuned placement while lagging behind.
		const Elevate::Guid followerGuid = follower->GetGuid();
		if (!m_hasFollowerOffset || m_cachedFollowerGuid != followerGuid)
		{
			const Quat invCamRot = QuatInverseUnit(camRot);
			const Quat followerRot = NormalizeQuat(followerTransform.GetRotationQuat());

			m_followerPosOffset = QuatRotate(invCamRot, followerTransform.GetPosition() - camPos);
			m_followerRotOffset = PackQuat(NormalizeQuat(QuatMul(invCamRot, followerRot)));
			m_followerScaleOffset = followerTransform.GetScale();
			m_cachedFollowerGuid = followerGuid;
			m_hasFollowerOffset = true;
		}

		const Quat offsetRot = UnpackQuat(m_followerRotOffset);
		const glm::vec3 targetPos = camPos + QuatRotate(camRot, m_followerPosOffset);
		const Quat targetRot = NormalizeQuat(QuatMul(camRot, offsetRot));

		const float dt = std::max(0.0f, Elevate::Time::GetDeltaTime());
		// Exponential smoothing: framerate-independent and snappy for a light pistol (Glock-like).
		const float t = 1.0f - std::exp(-m_followSpeed * dt);
		const float clampedT = glm::clamp(t, 0.0f, 1.0f);

		const glm::vec3 currentPos = followerTransform.GetPosition();
		const Quat currentRot = NormalizeQuat(followerTransform.GetRotationQuat());
		const glm::vec3 currentScale = followerTransform.GetScale();

		follower->SetPosition(glm::mix(currentPos, targetPos, clampedT));
		follower->SetRotationQuat(NlerpQuat(currentRot, targetRot, clampedT));
		follower->SetScale(glm::mix(currentScale, m_followerScaleOffset, clampedT));
	}
}
