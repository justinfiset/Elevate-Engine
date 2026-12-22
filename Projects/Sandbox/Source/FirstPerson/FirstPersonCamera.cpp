#include <cmath>
#include <cstddef>
#include <algorithm>

#include <glm/glm.hpp>

#include "FirstPersonCamera.h"
#include "DestructibleTarget.h"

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
import Elevate.Foundations.CoreLogger;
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

		// Limit a rotation to at most maxAngle radians from identity, taking the
		// shortest arc. Used to cap how far the smoothed weapon can lag behind its
		// target pose during fast camera turns.
		Quat ClampRotationAngle(Quat q, float maxAngle)
		{
			q = NormalizeQuat(q);
			if (q.w < 0.0f)
			{
				q = MakeQuat(-q.w, -q.x, -q.y, -q.z);
			}

			const float angle = 2.0f * std::acos(glm::clamp(q.w, -1.0f, 1.0f));
			if (angle <= maxAngle || angle <= 0.000001f)
			{
				return q;
			}

			const float t = maxAngle / angle;
			const float sinAngle = std::sin(angle);
			if (std::abs(sinAngle) < 0.0001f)
			{
				return NormalizeQuat(MakeQuat(1.0f + (q.w - 1.0f) * t, q.x * t, q.y * t, q.z * t));
			}

			const float s0 = std::sin((1.0f - t) * angle) / sinAngle;
			const float s1 = std::sin(t * angle) / sinAngle;
			return NormalizeQuat(MakeQuat(s0 + s1 * q.w, s1 * q.x, s1 * q.y, s1 * q.z));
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
		m_isAiming = false;
		m_aimBlend = 0.0f;
		m_recoil = 0.0f;
		m_recoilVelocity = 0.0f;
		m_recoilSideSign = 1.0f;
		m_suppressNextFire = false;
		m_wasGamepadFireDown = false;
	}

	void FirstPersonCamera::Update()
	{
		const float deltaTime = Elevate::Time::GetDeltaTime();

		const Elevate::GamepadSnapshot gamepad = Elevate::Input::GetGamepad();
		if (gamepad.connected)
		{
			const glm::vec2 look = gamepad.GetStick(Elevate::GamepadAxis::RightX, Elevate::GamepadAxis::RightY, m_gamepadLookDeadZone);

			const float lookScale = m_gamepadLookSensitivity * deltaTime;
			m_yaw -= look.x * lookScale;
			m_pitch -= look.y * lookScale;
			m_pitch = glm::clamp(m_pitch, -89.0f, 89.0f);
		}

		Elevate::Transform& transform = gameObject->GetTransform();

		UpdateAim(deltaTime);
		UpdateWeaponRecoil(deltaTime);

		const Quat yawRotation = QuatFromEulerDegrees(glm::vec3(0.0f, m_yaw, 0.0f));
		const Quat pitchRotation = QuatFromEulerDegrees(glm::vec3(m_pitch, 0.0f, 0.0f));
		Quat viewRotation = NormalizeQuat(QuatMul(yawRotation, pitchRotation));

		if (m_cameraRecoilKick != 0.0f && m_recoil != 0.0f)
		{
			const Quat cameraKick = QuatFromEulerDegrees(glm::vec3(m_cameraRecoilKick * m_recoil, 0.0f, 0.0f));
			viewRotation = NormalizeQuat(QuatMul(viewRotation, cameraKick));
		}

		transform.SetRotationQuat(viewRotation);

		UpdateWeaponFollow();
	}

	void FirstPersonCamera::TryFireShot()
	{
		auto* scene = gameObject ? gameObject->GetScene() : nullptr;
		if (!scene || !Elevate::PhysicsSystem::IsInitialized())
		{
			return;
		}

		// Use world-space transform (camera may be parented to the player).
		const glm::mat4 world = gameObject->GenGlobalMatrix();
		const glm::vec3 origin = glm::vec3(world[3]);
		glm::vec3 direction = -glm::vec3(world[2]);
		const float dirLen = glm::length(direction);
		if (dirLen <= 0.000001f)
		{
			return;
		}
		direction /= dirLen;

		// Ignore the player body so firing from inside the capsule never
		// registers a self-hit or blocks shots into the world.
		const Elevate::IPhysicsRigidbody* ignoredPlayerBody = nullptr;
		for (auto walker = gameObject->GetParent(); walker; walker = walker->GetParent())
		{
			ignoredPlayerBody = walker->GetComponent<Elevate::Rigidbody>();
			if (ignoredPlayerBody)
			{
				break;
			}
		}

		Elevate::PhysicsHit hit;
		if (!Elevate::PhysicsSystem::Get().Raycast(origin, direction, glm::max(m_shotRange, 0.0f), hit, ignoredPlayerBody))
		{
			return;
		}

		const Elevate::GameObject* hitObject = nullptr;
		if (hit.rigidbody)
		{
			// Rigidbody currently exposes no owner pointer, so resolve by position.
			const glm::vec3 hitBodyPos = hit.rigidbody->GetPosition();
			float bestDistance = 0.35f;
			const auto roots = scene->GetRootObjects();
			std::vector<std::shared_ptr<Elevate::GameObject>> stack;
			stack.reserve(roots.size());
			for (const auto& root : roots)
			{
				if (root)
				{
					stack.push_back(root.ToShared());
				}
			}

			while (!stack.empty())
			{
				auto current = stack.back();
				stack.pop_back();
				if (!current)
				{
					continue;
				}

				const auto* body = current->GetComponent<Elevate::Rigidbody>();
				if (body == hit.rigidbody)
				{
					hitObject = current.get();
					break;
				}
				if (body)
				{
					const float d = glm::length(current->GetTransform().GetPosition() - hitBodyPos);
					if (d < bestDistance)
					{
						bestDistance = d;
						hitObject = current.get();
					}
				}

				for (const auto& child : current->GetChilds())
				{
					if (child)
					{
						stack.push_back(child.ToShared());
					}
				}
			}
		}

		if (!hitObject)
		{
			// Fallback: allow non-physics targets too by using hit position.
			float bestDistance = 0.75f;
			const auto roots = scene->GetRootObjects();
			std::vector<std::shared_ptr<Elevate::GameObject>> stack;
			for (const auto& root : roots)
			{
				if (root)
				{
					stack.push_back(root.ToShared());
				}
			}
			while (!stack.empty())
			{
				auto current = stack.back();
				stack.pop_back();
				if (!current)
				{
					continue;
				}

				if (auto* target = current->GetComponent<DestructibleTarget>())
				{
					const float d = glm::length(current->GetTransform().GetPosition() - hit.position);
					if (d < bestDistance)
					{
						bestDistance = d;
						hitObject = current.get();
					}
				}

				for (const auto& child : current->GetChilds())
				{
					if (child)
					{
						stack.push_back(child.ToShared());
					}
				}
			}
		}

		if (!hitObject)
		{
			return;
		}

#ifdef EE_USES_WWISE
		if (auto hitEvent = m_hitmarkerEvent.ToShared(); hitEvent && hitEvent->IsValid())
		{
			auto follower = m_follower.ToShared();
			Elevate::IAudioObject* emitter = follower ? static_cast<Elevate::IAudioObject*>(follower.get()) : static_cast<Elevate::IAudioObject*>(gameObject);
			if (hitEvent->GetEventId() != 0)
			{
				Elevate::SoundEngine::PostEvent(hitEvent->GetEventId(), emitter);
			}
			else
			{
				Elevate::SoundEngine::PostEvent(hitEvent->GetEventName().c_str(), emitter);
			}
		}
#endif

		if (auto* target = const_cast<Elevate::GameObject*>(hitObject)->GetComponent<DestructibleTarget>())
		{
			const float remaining = target->ApplyDamage(m_shotDamage);
			Elevate::CoreLogger::Trace("Hit '{}' for {} damage ({} hp left)", hitObject->GetName(), m_shotDamage, remaining);
		}
		else
		{
			Elevate::CoreLogger::Trace("Hit '{}' (no DestructibleTarget)", hitObject->GetName());
		}
	}

	void FirstPersonCamera::UpdateWeaponRecoil(float deltaTime)
	{
		const float dt = glm::clamp(deltaTime, 0.0f, 0.05f);

		const Elevate::GamepadSnapshot gamepad = Elevate::Input::GetGamepad();
		const float rightTrigger = gamepad.connected ? gamepad.axes[static_cast<std::size_t>(Elevate::GamepadAxis::RightTrigger)] : 0.0f;
		const bool gamepadFireHeld = gamepad.connected && rightTrigger > 0.5f;
		const bool gamepadFireDown = gamepadFireHeld && !m_wasGamepadFireDown;
		m_wasGamepadFireDown = gamepadFireHeld;

		// Mouse fire requires captured mouse look; controller fire works as soon as gameplay is active.
		const bool canMouseFire = m_mouseLookEnabled && Elevate::Application::GetGameState() == Elevate::GameContextState::Runtime;
		const bool canGamepadFire = gamepad.connected && Elevate::Application::GetGameState() == Elevate::GameContextState::Runtime;

		// Down = press frame, Pressed = held; fire once per click/trigger pull.
		const bool leftDown = Elevate::Input::IsMouseButtonDown(Elevate::MouseButton::Left);
		const bool leftHeld = leftDown || Elevate::Input::IsMouseButtonPressed(Elevate::MouseButton::Left);

		if (!leftHeld)
		{
			m_suppressNextFire = false;
		}

		const bool firePressed = (canMouseFire && leftDown && !m_suppressNextFire) || (canGamepadFire && gamepadFireDown);
		if (canMouseFire && leftDown && m_suppressNextFire)
		{
			m_suppressNextFire = false;
		}

		if (firePressed)
		{
			m_recoilVelocity += m_recoilImpulse;
			m_recoilSideSign = -m_recoilSideSign;

			TryFireShot();

#ifdef EE_USES_WWISE
			if (auto shotEvent = m_shotEvent.ToShared(); shotEvent && shotEvent->IsValid())
			{
				auto follower = m_follower.ToShared();
				Elevate::IAudioObject* emitter =
					follower ? static_cast<Elevate::IAudioObject*>(follower.get()) : static_cast<Elevate::IAudioObject*>(gameObject);
				if (shotEvent->GetEventId() != 0)
				{
					Elevate::SoundEngine::PostEvent(shotEvent->GetEventId(), emitter);
				}
				else
				{
					Elevate::SoundEngine::PostEvent(shotEvent->GetEventName().c_str(), emitter);
				}
			}
#endif
		}

		// Damped spring, slightly underdamped so the muzzle settles with a little overshoot.
		const float stiffness = glm::max(m_recoilStiffness, 0.0f);
		const float damping = glm::max(m_recoilDamping, 0.0f);
		m_recoilVelocity += (-stiffness * m_recoil - damping * m_recoilVelocity) * dt;
		m_recoil = glm::clamp(m_recoil + m_recoilVelocity * dt, -1.0f, 3.0f);

		if (std::abs(m_recoil) < 0.0005f && std::abs(m_recoilVelocity) < 0.0005f)
		{
			m_recoil = 0.0f;
			m_recoilVelocity = 0.0f;
		}
	}

	void FirstPersonCamera::UpdateAim(float deltaTime)
	{
		const float dt = std::max(0.0f, deltaTime);

		const Elevate::GamepadSnapshot gamepad = Elevate::Input::GetGamepad();
		const float leftTrigger = gamepad.connected ? gamepad.axes[static_cast<std::size_t>(Elevate::GamepadAxis::LeftTrigger)] : 0.0f;

		const bool inRuntime = Elevate::Application::GetGameState() == Elevate::GameContextState::Runtime;
		const bool canMouseAim = m_mouseLookEnabled && inRuntime;
		const bool canGamepadAim = gamepad.connected && inRuntime;

		// Start aiming on the press frame and keep it held.
		const bool rightHeld =
			Elevate::Input::IsMouseButtonPressed(Elevate::MouseButton::Right) || Elevate::Input::IsMouseButtonDown(Elevate::MouseButton::Right);

		m_isAiming = (canMouseAim && rightHeld) || (canGamepadAim && leftTrigger > 0.5f);

		const float targetBlend = m_isAiming ? 1.0f : 0.0f;
		const float blend = 1.0f - std::exp(-glm::max(m_aimSpeed, 0.001f) * dt);
		m_aimBlend = glm::mix(m_aimBlend, targetBlend, glm::clamp(blend, 0.0f, 1.0f));
		if (m_aimBlend < 0.0001f)
		{
			m_aimBlend = 0.0f;
		}
	}

	void FirstPersonCamera::Destroy()
	{
		m_mouseLookEnabled = false;
		m_isAiming = false;
		m_aimBlend = 0.0f;
		m_recoil = 0.0f;
		m_recoilVelocity = 0.0f;
		m_suppressNextFire = false;
		m_wasGamepadFireDown = false;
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
				m_isAiming = false;
				m_aimBlend = 0.0f;
				m_recoil = 0.0f;
				m_recoilVelocity = 0.0f;
				m_suppressNextFire = false;
				m_wasGamepadFireDown = false;
				Elevate::Input::SetCursorMode(Elevate::CursorMode::Normal);
			}
			return;
		}

		if (auto* keyEvent = dynamic_cast<Elevate::KeyPressedEvent*>(&event))
		{
			if (keyEvent->GetKeyCode() == Elevate::KeyCode::Escape)
			{
				m_mouseLookEnabled = false;
				m_isAiming = false;
				m_aimBlend = 0.0f;
				m_recoil = 0.0f;
				m_recoilVelocity = 0.0f;
				m_suppressNextFire = false;
				m_wasGamepadFireDown = false;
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
				// Don't fire the click that enables mouse look.
				m_suppressNextFire = true;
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
			m_hasSmoothedFollowPose = false;
			m_cachedFollowerGuid = Elevate::Guid{};
			return;
		}

		// Avoid self-follow / invalid refs / cross-scene stale refs (play-mode snapshots).
		// Never clear m_follower here: it is a serialized user reference.
		if (follower.get() == gameObject)
		{
			m_hasFollowerOffset = false;
			m_hasSmoothedFollowPose = false;
			m_cachedFollowerGuid = Elevate::Guid{};
			return;
		}

		const bool bothHaveScene = follower->GetScene() != nullptr && gameObject->GetScene() != nullptr;
		if (bothHaveScene && follower->GetScene() != gameObject->GetScene())
		{
			m_hasFollowerOffset = false;
			m_hasSmoothedFollowPose = false;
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
			m_hasSmoothedFollowPose = false;
		}

		const Quat offsetRot = UnpackQuat(m_followerRotOffset);
		const glm::vec3 blendedOffset = glm::mix(m_followerPosOffset, m_aimPositionOffset, glm::clamp(m_aimBlend, 0.0f, 1.0f));
		const glm::vec3 targetPos = camPos + QuatRotate(camRot, blendedOffset);
		const Quat targetRot = NormalizeQuat(QuatMul(camRot, offsetRot));

		const float dt = glm::clamp(Elevate::Time::GetDeltaTime(), 0.0f, 0.05f);
		// Exponential smoothing: framerate-independent and snappy for a light pistol (Glock-like).
		const float speed = glm::max(m_followSpeed, 0.0f);
		const float posT = glm::clamp(1.0f - std::exp(-speed * dt), 0.0f, 1.0f);
		// Follow rotation slightly faster than position to avoid a floaty/jittery feel.
		const float rotT = glm::clamp(1.0f - std::exp(-speed * 1.75f * dt), 0.0f, 1.0f);

		if (!m_hasSmoothedFollowPose)
		{
			m_smoothedFollowPos = targetPos;
			m_smoothedFollowRot = PackQuat(targetRot);
			m_hasSmoothedFollowPose = true;
		}
		else
		{
			m_smoothedFollowPos = glm::mix(m_smoothedFollowPos, targetPos, posT);
			const Quat smoothedRot = NlerpQuat(UnpackQuat(m_smoothedFollowRot), targetRot, rotT);

			// Cap how far the smoothed weapon can lag behind its target pose. Fast
			// yaw turns otherwise leave the gun almost horizontal. Only the lag
			// introduced by smoothing is clamped (authored offset stays intact).
			const Quat lagFromTarget = NormalizeQuat(QuatMul(QuatInverseUnit(targetRot), smoothedRot));
			const float maxLagRad = glm::radians(glm::max(m_maxFollowAngleDeg, 0.0f));
			const Quat clampedLag = ClampRotationAngle(lagFromTarget, maxLagRad);
			m_smoothedFollowRot = PackQuat(NormalizeQuat(QuatMul(targetRot, clampedLag)));
		}

		// Snap tiny residual motion to avoid visible micro-jitter when nearly settled.
		const Quat followRot = UnpackQuat(m_smoothedFollowRot);
		const float followDot = followRot.w * targetRot.w + followRot.x * targetRot.x + followRot.y * targetRot.y + followRot.z * targetRot.z;
		const float rotError = 2.0f * std::acos(glm::clamp(std::abs(followDot), -1.0f, 1.0f));
		const float posError = glm::length(targetPos - m_smoothedFollowPos);
		if (rotError < glm::radians(0.05f) && posError < 0.0005f)
		{
			m_smoothedFollowPos = targetPos;
			m_smoothedFollowRot = PackQuat(targetRot);
		}

		const glm::vec3 currentScale = followerTransform.GetScale();
		glm::vec3 outputPos = m_smoothedFollowPos;
		Quat outputRot = UnpackQuat(m_smoothedFollowRot);

		// Apply recoil on top of the un-recoiled follow pose so the shot kicks immediately without compounding.
		if (m_recoil != 0.0f)
		{
			const float hipAmount = 1.0f - glm::clamp(m_aimBlend, 0.0f, 1.0f);
			const float adsScale = glm::mix(0.7f, 1.0f, hipAmount);
			outputPos += QuatRotate(camRot, m_recoilPositionKick * (m_recoil * adsScale));

			// Fade the side kick while aiming; at ADS it reads as sliding, not recoil.
			const Quat recoilLocal =
				QuatFromEulerDegrees(glm::vec3(m_recoilRotationKick * m_recoil * adsScale, 0.0f, m_recoilSideKick * m_recoil * m_recoilSideSign * hipAmount));
			// The pistol mesh is yawed 180 deg, so conjugate the kick into body space.
			const Quat recoilInBodySpace = NormalizeQuat(QuatMul(QuatMul(camRot, recoilLocal), QuatInverseUnit(camRot)));
			outputRot = NormalizeQuat(QuatMul(recoilInBodySpace, outputRot));
		}

		follower->SetPosition(outputPos);
		follower->SetRotationQuat(outputRot);
		follower->SetScale(glm::mix(currentScale, m_followerScaleOffset, posT));
	}
}
