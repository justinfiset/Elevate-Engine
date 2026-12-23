module;

#include <RmlUi/Core.h>
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/Input.h>
#include <RmlUi/Core/StyleSheetContainer.h>
#include <RmlUi/Core/Types.h>

#include <string>
#include <algorithm>
#include <memory>

export module Elevate.UI.RmlUIBackend;

export import Elevate.UI.IUIBackend;

// Foundations
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Paths;
// Core
import Elevate.Core.Events;
import Elevate.Core.Window;
// Input
import Elevate.Input;
// Renderer
import Elevate.Renderer.Renderer;
// UI
import Elevate.UI.RmlUI.FileInterface;
import Elevate.UI.RmlUI.RenderInterface;
import Elevate.UI.RmlUI.SystemInterface;

export namespace Elevate::UI
{
	// Default styles applied before each document's own sheets. RmlUi's built-in
	// defaults leave <body> as an inline, absolutely positioned element with a
	// zero-sized box, which would offset the entire document to the top-left.
	constexpr const char* DefaultStyleSheet = R"RCSS(
* { pointer-events: auto; }

body {
	display: block;
	width: 100%;
	height: 100%;
	margin: 0dp;
	padding: 0dp;
	color: white;
	font-size: 16dp;
	/* Let mouse events fall through to the game/editor outside actual UI elements. */
	pointer-events: none;
}

div, p, h1, h2, h3, h4, h5, h6, ul, ol, li, section, header, footer, nav, article {
	display: block;
}

button, input, select, textarea {
	display: inline-block;
}

em { font-style: italic; }
strong { font-weight: bold; }
)RCSS";

	class RmlUIBackend final : public IUIBackend
	{
	public:
		RmlUIBackend() = default;

		~RmlUIBackend() override
		{
			Shutdown();
		}

		bool Initialize(Window& window) override
		{
			if (m_initialized)
			{
				return true;
			}

			m_window = &window;
			m_systemInterface = std::make_unique<RmlSystemInterface>(window);
			m_fileInterface = std::make_unique<RmlFileInterface>();
			m_renderInterface = std::make_unique<RmlRenderInterface>();

			Rml::SetSystemInterface(m_systemInterface.get());
			Rml::SetFileInterface(m_fileInterface.get());
			Rml::SetRenderInterface(m_renderInterface.get());

			const int width = std::max(1, static_cast<int>(window.GetFramebufferWidth()));
			const int height = std::max(1, static_cast<int>(window.GetFramebufferHeight()));

			if (!Rml::Initialise())
			{
				CoreLogger::Error("[RmlUi] Failed to initialise RmlUi.");
				Rml::SetSystemInterface(nullptr);
				Rml::SetFileInterface(nullptr);
				Rml::SetRenderInterface(nullptr);
				m_renderInterface.reset();
				m_fileInterface.reset();
				m_systemInterface.reset();
				return false;
			}

			// Load a default font and base stylesheet so documents do not need to provide them.
			LoadDefaultFonts();
			m_defaultStyleSheet = Rml::Factory::InstanceStyleSheetString(DefaultStyleSheet);

			m_renderInterface->SetViewport(width, height);
			m_context = Rml::CreateContext("ElevateUI", Rml::Vector2i(width, height), m_renderInterface.get());
			if (!m_context)
			{
				CoreLogger::Error("[RmlUi] Failed to create UI context.");
				Shutdown();
				return false;
			}
			m_context->EnableMouseCursor(true);

			m_initialized = true;

			LoadDocument("content://UI/Test.rml"); // todo : remove this test

			return true;
		}

		void Shutdown() override
		{
			if (!m_initialized)
			{
				return;
			}

			if (m_context)
			{
				Rml::RemoveContext(m_context->GetName());
				m_context = nullptr;
			}

			m_defaultStyleSheet.reset();
			Rml::Shutdown();
			Rml::SetSystemInterface(nullptr);
			Rml::SetFileInterface(nullptr);
			Rml::SetRenderInterface(nullptr);

			m_renderInterface.reset();
			m_fileInterface.reset();
			m_systemInterface.reset();
			m_initialized = false;
		}

		void Update(float deltaTime) override
		{
			(void)deltaTime;
			if (m_context)
			{
				m_context->Update();
			}
		}

		void Render() override
		{
			if (!m_context)
			{
				return;
			}

			// ImGui restores the viewport to the editor's Scene View size after
			// drawing, so restore the full-framebuffer viewport before rendering
			// the UI to match the context dimensions and scissor coordinates.
			const Rml::Vector2i dimensions = m_context->GetDimensions();
			Renderer::SetViewport(0, 0, dimensions.x, dimensions.y);
			Renderer::SetScissorEnabled(false);
			Renderer::InvalidateStateCache();
			m_renderInterface->SetViewport(dimensions.x, dimensions.y);
			m_context->Render();

			Renderer::SetScissorEnabled(false);
			Renderer::InvalidateStateCache();
		}

		void OnResize(unsigned int width, unsigned int height) override
		{
			if (!m_context)
			{
				return;
			}

			const int w = std::max(1, static_cast<int>(width));
			const int h = std::max(1, static_cast<int>(height));
			m_context->SetDimensions(Rml::Vector2i(w, h));
			m_renderInterface->SetViewport(w, h);
		}

		bool OnEvent(Event& event) override
		{
			if (!m_context)
			{
				return false;
			}

			switch (event.GetEventType())
			{
			case EventType::KeyPressed:
			{
				const auto& e = static_cast<KeyPressedEvent&>(event);
				UpdateModifierState(e.GetKeyCode(), true);
				return !m_context->ProcessKeyDown(ConvertKey(e.GetKeyCode()), m_modifierState);
			}
			case EventType::KeyReleased:
			{
				const auto& e = static_cast<KeyReleasedEvent&>(event);
				UpdateModifierState(e.GetKeyCode(), false);
				return !m_context->ProcessKeyUp(ConvertKey(e.GetKeyCode()), m_modifierState);
			}
			case EventType::KeyTyped:
			{
				const auto& e = static_cast<KeyTypedEvent&>(event);
				// GlfwWindow passes the Unicode code point through KeyTypedEvent.
				return !m_context->ProcessTextInput(static_cast<Rml::Character>(e.GetKeyCode()));
			}
			case EventType::MouseMoved:
			{
				const auto& e = static_cast<MouseMovedEvent&>(event);
				const auto [x, y] = ToContextCoordinates(e.GetX(), e.GetY());
				return !m_context->ProcessMouseMove(x, y, m_modifierState);
			}
			case EventType::MouseButtonPressed:
			{
				const auto& e = static_cast<MouseButtonPressedEvent&>(event);
				const int button = static_cast<int>(e.GetMouseButton());
				return !m_context->ProcessMouseButtonDown(button, m_modifierState);
			}
			case EventType::MouseButtonReleased:
			{
				const auto& e = static_cast<MouseButtonReleasedEvent&>(event);
				const int button = static_cast<int>(e.GetMouseButton());
				return !m_context->ProcessMouseButtonUp(button, m_modifierState);
			}
			case EventType::MouseScrolled:
			{
				const auto& e = static_cast<MouseScrolledEvent&>(event);
				// RmlUi expects positive wheel delta to scroll right/down,
				// whereas GLFW reports positive Y for scrolling up.
				return !m_context->ProcessMouseWheel(Rml::Vector2f(e.GetXOffset(), -e.GetYOffset()), m_modifierState);
			}
			default:
				return false;
			}
		}

		Rml::Context* GetContext() const
		{
			return m_context;
		}

		Rml::ElementDocument* LoadDocument(const std::string& path)
		{
			if (!m_context)
			{
				return nullptr;
			}

			std::string resolvedPath = PathResolver::Resolve(path).string();
			Rml::ElementDocument* document = m_context->LoadDocument(resolvedPath);

			if (!document)
			{
				CoreLogger::Error("[RmlUi] Failed to load document: {}", resolvedPath);
				return nullptr;
			}

			// Merge the engine defaults first so the document's own sheets take precedence.
			if (m_defaultStyleSheet)
			{
				static const Rml::StyleSheetContainer emptySheets;
				const Rml::StyleSheetContainer& documentSheets = document->GetStyleSheetContainer() ? *document->GetStyleSheetContainer() : emptySheets;
				document->SetStyleSheetContainer(m_defaultStyleSheet->CombineStyleSheetContainer(documentSheets));
				document->UpdateDocument();
			}

			document->Show();
			CoreLogger::Trace("[RmlUi] Loaded document: {}", resolvedPath);
			return document;
		}

	private:
		static void LoadDefaultFonts()
		{
			const char* fonts[] = {
				"engine://Fonts/FiraCode/FiraCode-Regular.ttf", "engine://Fonts/FiraCode/FiraCode-Medium.ttf", "engine://Fonts/FiraCode/FiraCode-Bold.ttf"};
			for (const char* font : fonts)
			{
				if (!Rml::LoadFontFace(font))
				{
					CoreLogger::Warn("[RmlUi] Could not load default font: {}", font);
				}
			}
		}

		std::pair<int, int> ToContextCoordinates(float windowX, float windowY) const
		{
			const int windowWidth = std::max(1u, m_window->GetWidth());
			const int windowHeight = std::max(1u, m_window->GetHeight());
			const Rml::Vector2i dims = m_context->GetDimensions();

			const float scaleX = static_cast<float>(dims.x) / static_cast<float>(windowWidth);
			const float scaleY = static_cast<float>(dims.y) / static_cast<float>(windowHeight);
			return {static_cast<int>(windowX * scaleX), static_cast<int>(windowY * scaleY)};
		}

		void UpdateModifierState(KeyCode key, bool pressed)
		{
			const int keyValue = static_cast<int>(key);
			switch (key)
			{
			case KeyCode::LeftShift:
			case KeyCode::RightShift:
				SetModifierBit(Rml::Input::KM_SHIFT, pressed);
				break;
			case KeyCode::LeftControl:
			case KeyCode::RightControl:
				SetModifierBit(Rml::Input::KM_CTRL, pressed);
				break;
			case KeyCode::LeftAlt:
			case KeyCode::RightAlt:
				SetModifierBit(Rml::Input::KM_ALT, pressed);
				break;
			case KeyCode::LeftSuper:
			case KeyCode::RightSuper:
				SetModifierBit(Rml::Input::KM_META, pressed);
				break;
			case KeyCode::CapsLock:
				if (pressed)
					m_modifierState ^= Rml::Input::KM_CAPSLOCK;
				break;
			case KeyCode::NumLock:
				if (pressed)
					m_modifierState ^= Rml::Input::KM_NUMLOCK;
				break;
			case KeyCode::ScrollLock:
				if (pressed)
					m_modifierState ^= Rml::Input::KM_SCROLLLOCK;
				break;
			default:
				(void)keyValue;
				break;
			}
		}

		void SetModifierBit(int bit, bool pressed)
		{
			if (pressed)
				m_modifierState |= bit;
			else
				m_modifierState &= ~bit;
		}

		/// Maps GLFW-based Elevate KeyCode values to RmlUi's KeyIdentifier enum.
		static Rml::Input::KeyIdentifier ConvertKey(KeyCode key)
		{
			switch (key)
			{
			case KeyCode::A:
				return Rml::Input::KI_A;
			case KeyCode::B:
				return Rml::Input::KI_B;
			case KeyCode::C:
				return Rml::Input::KI_C;
			case KeyCode::D:
				return Rml::Input::KI_D;
			case KeyCode::E:
				return Rml::Input::KI_E;
			case KeyCode::F:
				return Rml::Input::KI_F;
			case KeyCode::G:
				return Rml::Input::KI_G;
			case KeyCode::H:
				return Rml::Input::KI_H;
			case KeyCode::I:
				return Rml::Input::KI_I;
			case KeyCode::J:
				return Rml::Input::KI_J;
			case KeyCode::K:
				return Rml::Input::KI_K;
			case KeyCode::L:
				return Rml::Input::KI_L;
			case KeyCode::M:
				return Rml::Input::KI_M;
			case KeyCode::N:
				return Rml::Input::KI_N;
			case KeyCode::O:
				return Rml::Input::KI_O;
			case KeyCode::P:
				return Rml::Input::KI_P;
			case KeyCode::Q:
				return Rml::Input::KI_Q;
			case KeyCode::R:
				return Rml::Input::KI_R;
			case KeyCode::S:
				return Rml::Input::KI_S;
			case KeyCode::T:
				return Rml::Input::KI_T;
			case KeyCode::U:
				return Rml::Input::KI_U;
			case KeyCode::V:
				return Rml::Input::KI_V;
			case KeyCode::W:
				return Rml::Input::KI_W;
			case KeyCode::X:
				return Rml::Input::KI_X;
			case KeyCode::Y:
				return Rml::Input::KI_Y;
			case KeyCode::Z:
				return Rml::Input::KI_Z;

			case KeyCode::D0:
				return Rml::Input::KI_0;
			case KeyCode::D1:
				return Rml::Input::KI_1;
			case KeyCode::D2:
				return Rml::Input::KI_2;
			case KeyCode::D3:
				return Rml::Input::KI_3;
			case KeyCode::D4:
				return Rml::Input::KI_4;
			case KeyCode::D5:
				return Rml::Input::KI_5;
			case KeyCode::D6:
				return Rml::Input::KI_6;
			case KeyCode::D7:
				return Rml::Input::KI_7;
			case KeyCode::D8:
				return Rml::Input::KI_8;
			case KeyCode::D9:
				return Rml::Input::KI_9;

			case KeyCode::Space:
				return Rml::Input::KI_SPACE;
			case KeyCode::Apostrophe:
				return Rml::Input::KI_OEM_7;
			case KeyCode::Comma:
				return Rml::Input::KI_OEM_COMMA;
			case KeyCode::Minus:
				return Rml::Input::KI_OEM_MINUS;
			case KeyCode::Period:
				return Rml::Input::KI_OEM_PERIOD;
			case KeyCode::Slash:
				return Rml::Input::KI_OEM_2;
			case KeyCode::Semicolon:
				return Rml::Input::KI_OEM_1;
			case KeyCode::Equal:
				return Rml::Input::KI_OEM_PLUS;
			case KeyCode::LeftBracket:
				return Rml::Input::KI_OEM_4;
			case KeyCode::Backslash:
				return Rml::Input::KI_OEM_5;
			case KeyCode::RightBracket:
				return Rml::Input::KI_OEM_6;
			case KeyCode::GraveAccent:
				return Rml::Input::KI_OEM_3;

			case KeyCode::Backspace:
				return Rml::Input::KI_BACK;
			case KeyCode::Tab:
				return Rml::Input::KI_TAB;
			case KeyCode::Enter:
				return Rml::Input::KI_RETURN;
			case KeyCode::Pause:
				return Rml::Input::KI_PAUSE;
			case KeyCode::CapsLock:
				return Rml::Input::KI_CAPITAL;
			case KeyCode::Escape:
				return Rml::Input::KI_ESCAPE;
			case KeyCode::PageUp:
				return Rml::Input::KI_PRIOR;
			case KeyCode::PageDown:
				return Rml::Input::KI_NEXT;
			case KeyCode::End:
				return Rml::Input::KI_END;
			case KeyCode::Home:
				return Rml::Input::KI_HOME;
			case KeyCode::Left:
				return Rml::Input::KI_LEFT;
			case KeyCode::Up:
				return Rml::Input::KI_UP;
			case KeyCode::Right:
				return Rml::Input::KI_RIGHT;
			case KeyCode::Down:
				return Rml::Input::KI_DOWN;
			case KeyCode::PrintScreen:
				return Rml::Input::KI_SNAPSHOT;
			case KeyCode::Insert:
				return Rml::Input::KI_INSERT;
			case KeyCode::Delete:
				return Rml::Input::KI_DELETE;

			case KeyCode::LeftSuper:
				return Rml::Input::KI_LWIN;
			case KeyCode::RightSuper:
				return Rml::Input::KI_RWIN;
			case KeyCode::Menu:
				return Rml::Input::KI_APPS;

			case KeyCode::KP0:
				return Rml::Input::KI_NUMPAD0;
			case KeyCode::KP1:
				return Rml::Input::KI_NUMPAD1;
			case KeyCode::KP2:
				return Rml::Input::KI_NUMPAD2;
			case KeyCode::KP3:
				return Rml::Input::KI_NUMPAD3;
			case KeyCode::KP4:
				return Rml::Input::KI_NUMPAD4;
			case KeyCode::KP5:
				return Rml::Input::KI_NUMPAD5;
			case KeyCode::KP6:
				return Rml::Input::KI_NUMPAD6;
			case KeyCode::KP7:
				return Rml::Input::KI_NUMPAD7;
			case KeyCode::KP8:
				return Rml::Input::KI_NUMPAD8;
			case KeyCode::KP9:
				return Rml::Input::KI_NUMPAD9;
			case KeyCode::KPEnter:
				return Rml::Input::KI_NUMPADENTER;
			case KeyCode::KPMultiply:
				return Rml::Input::KI_MULTIPLY;
			case KeyCode::KPAdd:
				return Rml::Input::KI_ADD;
			case KeyCode::KPSubtract:
				return Rml::Input::KI_SUBTRACT;
			case KeyCode::KPDecimal:
				return Rml::Input::KI_DECIMAL;
			case KeyCode::KPDivide:
				return Rml::Input::KI_DIVIDE;
			case KeyCode::KPEqual:
				return Rml::Input::KI_OEM_NEC_EQUAL;

			case KeyCode::F1:
				return Rml::Input::KI_F1;
			case KeyCode::F2:
				return Rml::Input::KI_F2;
			case KeyCode::F3:
				return Rml::Input::KI_F3;
			case KeyCode::F4:
				return Rml::Input::KI_F4;
			case KeyCode::F5:
				return Rml::Input::KI_F5;
			case KeyCode::F6:
				return Rml::Input::KI_F6;
			case KeyCode::F7:
				return Rml::Input::KI_F7;
			case KeyCode::F8:
				return Rml::Input::KI_F8;
			case KeyCode::F9:
				return Rml::Input::KI_F9;
			case KeyCode::F10:
				return Rml::Input::KI_F10;
			case KeyCode::F11:
				return Rml::Input::KI_F11;
			case KeyCode::F12:
				return Rml::Input::KI_F12;
			case KeyCode::F13:
				return Rml::Input::KI_F13;
			case KeyCode::F14:
				return Rml::Input::KI_F14;
			case KeyCode::F15:
				return Rml::Input::KI_F15;
			case KeyCode::F16:
				return Rml::Input::KI_F16;
			case KeyCode::F17:
				return Rml::Input::KI_F17;
			case KeyCode::F18:
				return Rml::Input::KI_F18;
			case KeyCode::F19:
				return Rml::Input::KI_F19;
			case KeyCode::F20:
				return Rml::Input::KI_F20;
			case KeyCode::F21:
				return Rml::Input::KI_F21;
			case KeyCode::F22:
				return Rml::Input::KI_F22;
			case KeyCode::F23:
				return Rml::Input::KI_F23;
			case KeyCode::F24:
				return Rml::Input::KI_F24;

			case KeyCode::NumLock:
				return Rml::Input::KI_NUMLOCK;
			case KeyCode::ScrollLock:
				return Rml::Input::KI_SCROLL;
			case KeyCode::LeftShift:
				return Rml::Input::KI_LSHIFT;
			case KeyCode::RightShift:
				return Rml::Input::KI_RSHIFT;
			case KeyCode::LeftControl:
				return Rml::Input::KI_LCONTROL;
			case KeyCode::RightControl:
				return Rml::Input::KI_RCONTROL;
			case KeyCode::LeftAlt:
				return Rml::Input::KI_LMENU;
			case KeyCode::RightAlt:
				return Rml::Input::KI_RMENU;

			default:
				return Rml::Input::KI_UNKNOWN;
			}
		}

		Window* m_window = nullptr;

		bool m_initialized = false;
		int m_modifierState = 0;
		Rml::Context* m_context = nullptr;
		std::unique_ptr<RmlSystemInterface> m_systemInterface;
		std::unique_ptr<RmlFileInterface> m_fileInterface;
		std::unique_ptr<RmlRenderInterface> m_renderInterface;
		Rml::SharedPtr<Rml::StyleSheetContainer> m_defaultStyleSheet;
	};
}
