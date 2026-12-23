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
#ifdef EE_USES_WWISE
import Elevate.Audio.Wwise.WwiseEventAsset;
#endif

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

		// 0 = hip pose, 1 = fully aimed down sights. Used by the movement
		// controller to slow the player while aiming.
		float GetAimBlend() const
		{
			return m_aimBlend;
		}

	private:
		void UpdateWeaponFollow();
		void UpdateAim(float deltaTime);
		void UpdateWeaponRecoil(float deltaTime);
		void TryFireShot();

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

		// Maximum lag angle (degrees) between the weapon and its follow target.
		// Prevents the gun from swinging almost horizontal during fast turns.
		float m_maxFollowAngleDeg = 35.0f;
		PROPERTY(m_maxFollowAngleDeg);

		// Camera-local position the weapon moves to while aiming down sights.
		// The authored hip offset is blended toward this over m_aimSpeed.
		glm::vec3 m_aimPositionOffset{0.0f, -0.08f, -0.62f};
		PROPERTY(m_aimPositionOffset);

		// How quickly the weapon blends into/out of the aim pose.
		float m_aimSpeed = 14.0f;
		PROPERTY(m_aimSpeed);

		// Camera-local kick applied to the weapon on every shot: up and back.
		glm::vec3 m_recoilPositionKick{0.0f, 0.012f, 0.055f};
		PROPERTY(m_recoilPositionKick);

		// Muzzle rise (pitch, degrees) and alternating sideways wobble.
		float m_recoilRotationKick = 6.0f;
		PROPERTY(m_recoilRotationKick);
		float m_recoilSideKick = 0.8f;
		PROPERTY(m_recoilSideKick);

		// Small view pitch kick so shots punch the camera a touch.
		float m_cameraRecoilKick = 0.5f;
		PROPERTY(m_cameraRecoilKick);

		// Critically-damped recoil spring. Higher stiffness = faster snap back.
		float m_recoilStiffness = 650.0f;
		PROPERTY(m_recoilStiffness);
		float m_recoilDamping = 36.0f;
		PROPERTY(m_recoilDamping);

		// Velocity impulse added on fire (peaks at roughly impulse / sqrt(stiffness)).
		float m_recoilImpulse = 20.0f;
		PROPERTY(m_recoilImpulse);

		// Hitscan range and damage applied when the shot ray hits a DestructibleTarget.
		float m_shotRange = 100.0f;
		PROPERTY(m_shotRange);
		float m_shotDamage = 25.0f;
		PROPERTY(m_shotDamage);

#ifdef EE_USES_WWISE
		// Wwise event posted when the weapon fires.
		Elevate::EEObjectPtr<Elevate::WwiseEventAsset> m_shotEvent{nullptr};
		PROPERTY(m_shotEvent);

		// Wwise event posted when a shot hits something.
		Elevate::EEObjectPtr<Elevate::WwiseEventAsset> m_hitmarkerEvent{nullptr};
		PROPERTY(m_hitmarkerEvent);
#endif

		float m_recoil = 0.0f;
		float m_recoilVelocity = 0.0f;
		float m_recoilSideSign = 1.0f;

		// The left click that captures/locks the mouse must not also fire.
		bool m_suppressNextFire = false;

		// Rising-edge detection for controller trigger fire.
		bool m_wasGamepadFireDown = false;

		bool m_isAiming = false;
		float m_aimBlend = 0.0f;

		bool m_hasFollowerOffset = false;
		Elevate::Guid m_cachedFollowerGuid{};
		glm::vec3 m_followerPosOffset{0.0f};
		// Stored as (x, y, z, w) to avoid GLM quaternion header/module conflicts in this TU.
		glm::vec4 m_followerRotOffset{0.0f, 0.0f, 0.0f, 1.0f};
		glm::vec3 m_followerScaleOffset{1.0f};

		// Un-recoiled smoothed weapon pose so recoil doesn't compound into follow smoothing.
		bool m_hasSmoothedFollowPose = false;
		glm::vec3 m_smoothedFollowPos{0.0f};
		glm::vec4 m_smoothedFollowRot{0.0f, 0.0f, 0.0f, 1.0f};

		END_COMPONENT();
	};
}
