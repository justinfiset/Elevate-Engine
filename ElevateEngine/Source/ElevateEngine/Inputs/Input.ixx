module;

#include <glm/glm.hpp>
#include <ctype.h>
#include <cmath>
#include <cstdint>
#include <array>
#include <memory>

export module Elevate.Input;

import Elevate.Core.Events.KeyEvent;
import Elevate.Core.Events.MouseEvent;

import Elevate.Input.Buffer;

export import Elevate.Input.Keyboard;
export import Elevate.Input.Mouse;
export import Elevate.Input.Gamepad;
export import Elevate.Input.Joystick;

export namespace Elevate
{
	enum class CursorMode : uint8_t
	{
		Normal,
		Hidden,
		Locked
	};

	struct GamepadSnapshot
	{
		bool connected = false;
		std::array<bool, static_cast<std::size_t>(GamepadButton::Last) + 1> buttons{};
		std::array<float, static_cast<std::size_t>(GamepadAxis::Last) + 1> axes{};

		glm::vec2 GetStick(GamepadAxis xAxis, GamepadAxis yAxis, float deadZone = 0.15f) const
		{
			const glm::vec2 raw(axes[static_cast<std::size_t>(xAxis)], axes[static_cast<std::size_t>(yAxis)]);

			const float length = glm::length(raw);
			if (!std::isfinite(length) || length <= deadZone)
			{
				return glm::vec2(0.0f);
			}

			const float usableRange = glm::max(1.0f - deadZone, 0.0001f);
			const float magnitude = glm::min((length - deadZone) / usableRange, 1.0f);
			return (raw / length) * magnitude;
		}
	};

	class Input
	{
	public:
		virtual ~Input() = default;

		// Keyboard
		inline static bool IsKeyDown(KeyCode keycode)
		{
			return s_Instance->inputBuffer.IsKeyDown(keycode);
		}
		inline static bool IsKeyDown(char key)
		{
			return IsKeyDown((int)toupper(key));
		}

		inline static bool IsKeyUp(KeyCode keycode)
		{
			return s_Instance->inputBuffer.IsKeyUp(keycode);
		}
		inline static bool IsKeyUp(char key)
		{
			return IsKeyUp((int)toupper(key));
		}

		inline static bool IsKeyPressed(KeyCode keycode)
		{
			return s_Instance->inputBuffer.IsKeyPressed(keycode);
		}
		inline static bool IsKeyPressed(char key)
		{
			return IsKeyPressed((int)toupper(key));
		}

		// Mouse
		inline static bool IsMouseButtonDown(MouseButton button)
		{
			return s_Instance->inputBuffer.IsMouseButtonDown(button);
		}
		inline static bool IsMouseButtonPressed(MouseButton button)
		{
			return s_Instance->inputBuffer.IsMouseButtonPressed(button);
		}
		inline static bool IsMouseButtonUp(MouseButton button)
		{
			return s_Instance->inputBuffer.IsMouseButtonUp(button);
		}

		// Standard-mapped gamepad snapshot. Joystick index 0 is the first pad.
		inline static GamepadSnapshot GetGamepad(int joystickIndex = 0)
		{
			return s_Instance->GetGamepadImpl(joystickIndex);
		}

		inline static glm::vec2 GetMousePosition()
		{
			return s_Instance->GetMousePositionImpl();
		}
		inline static float GetMouseX()
		{
			return GetMousePosition().x;
		}
		inline static float GetMouseY()
		{
			return GetMousePosition().y;
		}

		// Cursor capture. Use Locked for FPS mouse look and Normal to restore UI
		// interaction. Web pointer lock must be requested from a user gesture.
		inline static void SetCursorMode(CursorMode mode)
		{
			s_Instance->SetCursorModeImpl(mode);
		}
		inline static CursorMode GetCursorMode()
		{
			return s_Instance->m_cursorMode;
		}

		inline static void SetMouseCapturedByUI(bool captured)
		{
			s_Instance->m_mouseCapturedByUI = captured;
		}
		inline static bool IsMouseCapturedByUI()
		{
			return s_Instance->m_mouseCapturedByUI;
		}
		inline static void SetTextInputActive(bool active)
		{
			s_Instance->m_textInputActive = active;
		}
		inline static bool IsTextInputActive()
		{
			return s_Instance->m_textInputActive;
		}

		// Mouse Impl
		virtual glm::vec2 GetMousePositionImpl() = 0;
		virtual void SetCursorModeImpl(CursorMode mode) = 0;
		virtual GamepadSnapshot GetGamepadImpl(int joystickIndex) = 0;

		// Has to be called before polling events to reset all the intermediates states of the keys (down or up)
		inline static void ManageMidStates()
		{
			s_Instance->inputBuffer.ManageMidSates();
		}
		inline static void ResetAllStates()
		{
			s_Instance->inputBuffer.ResetAllStates();
		}

		/// Managed Callbacks // Could be used to simulate inputs to an app by sending events
		// Keyboard
		inline static void OnKeyPressedEvent(KeyPressedEvent& e)
		{
			s_Instance->inputBuffer.SetKeyPressed(e.GetKeyCode(), e.GetRepeatCount());
		}
		inline static void OnKeyReleasedEvent(KeyReleasedEvent& e)
		{
			s_Instance->inputBuffer.SetKeyReleased(e.GetKeyCode());
		}
		// Mouse
		inline static void OnMouseButtonPressedEvent(MouseButtonPressedEvent& e)
		{
			s_Instance->inputBuffer.SetMouseButtonPressed(e.GetMouseButton());
		}
		inline static void OnMouseButtonReleasedEvent(MouseButtonReleasedEvent& e)
		{
			s_Instance->inputBuffer.SetMouseButtonReleased(e.GetMouseButton());
		}

	protected:
		void SetCursorModeState(CursorMode mode)
		{
			m_cursorMode = mode;
		}

	private:
		CursorMode m_cursorMode = CursorMode::Normal;
		bool m_mouseCapturedByUI = false;
		bool m_textInputActive = false;
		Internal::InputBuffer inputBuffer;
		static std::unique_ptr<Input> s_Instance;
	};
}
