module;

#include <cstdio>

#ifdef EE_PLATFORM_WEB
#include <emscripten.h>
#include <fstream>
#include <iterator>
#include <string>
#endif

#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"
#include "backends/imgui_impl_glfw.h"
#include "ImGuizmo.h"

#include <GLFW/glfw3.h>

module Elevate.Core.Layers.ImGuiLayer;

import Elevate.Foundations.CoreLogger;
import Elevate.Core.Application;
import Elevate.Renderer.Shaders;
import Elevate.Input;

namespace
{
	constexpr ImGuiKey FPSOverlayToggleKey = ImGuiKey_F3;
	constexpr ImGuiKey FPSOverlayAlternateToggleKey = ImGuiKey_GraveAccent;

#ifdef EE_PLATFORM_WEB
	constexpr char WebIniStorageKey[] = "elevate.imgui.ini";

	bool LoadIniFromLocalStorage(std::string& outIni)
	{
		const int byteLength = EM_ASM_INT(
			{
				const key = UTF8ToString($0);
				try
				{
					const value = localStorage.getItem(key);
					if (!value) return 0;
					return lengthBytesUTF8(value);
				}
				catch (e)
				{
					return 0;
				}
			},
			reinterpret_cast<int>(WebIniStorageKey)
		);

		if (byteLength <= 0)
			return false;

		std::string buffer(static_cast<size_t>(byteLength) + 1, '\0');
		const int written = EM_ASM_INT(
			{
				const key = UTF8ToString($0);
				try
				{
					const value = localStorage.getItem(key);
					if (!value) return 0;
					stringToUTF8(value, $1, $2);
					return lengthBytesUTF8(value);
				}
				catch (e)
				{
					return 0;
				}
			},
			reinterpret_cast<int>(WebIniStorageKey),
			reinterpret_cast<int>(buffer.data()),
			static_cast<int>(buffer.size())
		);

		if (written <= 0)
			return false;

		buffer.resize(static_cast<size_t>(written));
		outIni = buffer;
		return true;
	}

	bool LoadIniFromPreloadedFile(std::string& outIni)
	{
		std::ifstream file("/imgui.ini", std::ios::binary);
		if (!file.good())
			return false;

		std::string contents((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		if (contents.empty())
			return false;

		outIni = contents;
		return true;
	}

	void LoadWebIniSettings()
	{
		std::string ini;
		if (!LoadIniFromLocalStorage(ini))
			LoadIniFromPreloadedFile(ini);

		if (!ini.empty())
			ImGui::LoadIniSettingsFromMemory(ini.c_str(), ini.size());
	}

	void SaveWebIniSettings()
	{
		size_t iniSize = 0;
		const char* iniData = ImGui::SaveIniSettingsToMemory(&iniSize);
		if (!iniData || iniSize == 0)
			return;

		EM_ASM(
			{
				const key = UTF8ToString($0);
				const value = UTF8ToString($1, $2);
				try
				{
					localStorage.setItem(key, value);
				}
				catch (e)
				{
				}
			},
			reinterpret_cast<int>(WebIniStorageKey),
			reinterpret_cast<int>(iniData),
			static_cast<int>(iniSize)
		);
	}
#endif
}

Elevate::ImGuiLayer::ImGuiLayer()
	: Layer("ImGuiLayer")
{
}

Elevate::ImGuiLayer::~ImGuiLayer()
{
}

void Elevate::ImGuiLayer::OnAttach()
{
	// Setup Dear ImGui context
	IMGUI_CHECKVERSION();
	CoreLogger::Info("ImGui {} (version num: {})", IMGUI_VERSION, IMGUI_VERSION_NUM);

	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	(void)io;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; // Enable Keyboard Controls
	// Gamepad input is reserved for the active scene so gameplay buttons do not
	// also drive editor navigation.
	io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;	  // Enable Docking
	io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;	  // Enable Multi-Viewport / Platform Windows

#ifdef EE_PLATFORM_WEB
	// Web builds keep layout state in localStorage. The committed preloaded
	// /imgui.ini is only the first-run default, so disable ImGui's MEMFS file IO.
	io.IniFilename = nullptr;
	LoadWebIniSettings();
#endif

	// io.ConfigViewportsNoAutoMerge = true;
	// io.ConfigViewportsNoTaskBarIcon = true;

	// When viewports are enabled we tweak WindowRounding/WindowBg so platform windows can look identical to regular ones.
	ImGuiStyle& style = ImGui::GetStyle();
	if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
	{
		style.WindowRounding = 0.0f;
		style.Colors[ImGuiCol_WindowBg].w = 1.0f;
	}

	GLFWwindow* window = static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow());

	// Setup Platform/Renderer bindings#
	ImGui_ImplGlfw_InitForOpenGL(window, true);

#ifdef EE_PLATFORM_WEB
	ImGui_ImplOpenGL3_Init("#version 300 es");
#else
	ImGui_ImplOpenGL3_Init("#version 410 core");
#endif
}

void Elevate::ImGuiLayer::OnDetach()
{
#ifdef EE_PLATFORM_WEB
	if (ImGui::GetCurrentContext() && ImGui::GetIO().WantSaveIniSettings)
	{
		SaveWebIniSettings();
		ImGui::GetIO().WantSaveIniSettings = false;
	}
#endif

	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
}

void Elevate::ImGuiLayer::OnImGuiRender()
{
}

void Elevate::ImGuiLayer::OnImGuiRenderBegin()
{
	ImGui_ImplOpenGL3_NewFrame();
	ImGui_ImplGlfw_NewFrame();

	ImGui::NewFrame();
	Input::SetTextInputActive(ImGui::GetIO().WantTextInput);
	ImGuizmo::BeginFrame();
}

void Elevate::ImGuiLayer::OnImGuiRenderEnd()
{
	const bool mouseOverInteractiveUi = ImGui::IsAnyItemHovered() || ImGui::IsAnyItemActive();
	Input::SetMouseCapturedByUI(ImGui::GetIO().WantCaptureMouse && mouseOverInteractiveUi);

#ifndef EE_DIST
	if (ImGui::IsKeyPressed(FPSOverlayToggleKey, false) ||
		ImGui::IsKeyPressed(FPSOverlayAlternateToggleKey, false))
	{
		m_showFpsOverlay = !m_showFpsOverlay;
	}

	if (m_showFpsOverlay)
	{
		const ImGuiIO& io = ImGui::GetIO();
		const float frameTimeMs = io.Framerate > 0.0f ? 1000.0f / io.Framerate : 0.0f;

		char label[64];
		std::snprintf(label, sizeof(label), "%.1f FPS (%.2f ms)", io.Framerate, frameTimeMs);

		const ImVec2 textSize = ImGui::CalcTextSize(label);
		const ImVec2 padding(6.0f, 4.0f);
		const ImVec2 viewportPos = ImGui::GetMainViewport()->Pos;
		const ImVec2 min(viewportPos.x + 10.0f, viewportPos.y + 10.0f);
		const ImVec2 max(min.x + textSize.x + 2.0f * padding.x, min.y + textSize.y + 2.0f * padding.y);

		ImDrawList* drawList = ImGui::GetForegroundDrawList(ImGui::GetMainViewport());
		drawList->AddRectFilled(min, max, IM_COL32(0, 0, 0, 160), 4.0f);
		drawList->AddText(ImVec2(min.x + padding.x, min.y + padding.y), IM_COL32(255, 255, 255, 255), label);
	}
#endif

	ImGui::Render();

#ifdef EE_PLATFORM_WEB
	if (ImGui::GetIO().WantSaveIniSettings)
	{
		SaveWebIniSettings();
		ImGui::GetIO().WantSaveIniSettings = false;
	}
#endif

	// Rendering
	ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
	if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
	{
		GLFWwindow* backup_current_context = glfwGetCurrentContext();
		ImGui::UpdatePlatformWindows();
		ImGui::RenderPlatformWindowsDefault();
		glfwMakeContextCurrent(backup_current_context);
	}
}

void Elevate::ImGuiLayer::Cleanup()
{
	OnDetach();
}
