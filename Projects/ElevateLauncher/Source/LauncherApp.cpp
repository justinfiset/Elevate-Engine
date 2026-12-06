
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <ctime>
#include <cmath>
#include <filesystem>
#include <format>
#include <functional>
#include <future>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

// Elevate Launcher includes
#include "Managers/ProjectManager.h"
#include "Controllers/ProjectController.h"
#include "Models/Project.h"

#include <ElevateEngine.h>

import Elevate.Theme;

using namespace EL;

using ButtonAction = std::function<void()>;
using LauncherButton = std::pair<std::string, ButtonAction>;

namespace Color
{
	inline const ImVec4 Green = {0.098f, 0.529f, 0.329f, 1.0f};
	inline const ImVec4 Orange = {1.000f, 0.757f, 0.027f, 1.0f};
	inline const ImVec4 Red = {0.863f, 0.208f, 0.271f, 1.0f};
	inline const ImVec4 Accent = {0.2f, 0.4f, 0.8f, 1.0f};
	inline const ImVec4 Slate = {0.68f, 0.71f, 0.76f, 1.0f};
	inline const ImVec4 White = {1.0f, 1.0f, 1.0f, 1.0f};
}

class LauncherLayer : public Elevate::Layer
{
private:
	ProjectController& m_controller;

	static constexpr float headerHeight = 60.0f;

	static constexpr float padding = 10.0f;
	static constexpr float sidebarWidth = 300.0f;
	static constexpr float sidebarButtonHeight = 40.0f;
	static constexpr float closeButtonSize = 20.0f;

	std::shared_ptr<Elevate::Texture> m_elevateIcon = nullptr;
	std::shared_ptr<Elevate::Texture> m_createTexture = nullptr;
	std::shared_ptr<Elevate::Texture> m_voidTexture = nullptr;
	std::shared_ptr<Elevate::Texture> m_projectThumbnailPlaceholder = nullptr;
	std::unordered_map<std::string, std::shared_ptr<Elevate::Texture>> m_projectThumbnails;

	ImFont* m_defaultFont = nullptr;
	ImFont* m_headerFont = nullptr;
	ImFont* m_subHeaderFont = nullptr;
	ImFont* m_bigFont = nullptr;

	float m_fileDialogFade = 0.0f;

	std::array<LauncherButton, 2> m_projectOptions = {{{"New Project", [this]() { m_controller.SetActiveTab(LauncherTab::ProjectCreation); }},
		{"Open Project", [this]() { m_controller.SetActiveTab(LauncherTab::ProjectList); }}}};

	std::array<LauncherButton, 1> m_learningOptions = {{{"Documentation", [this]() { m_controller.OpenDocumentation(); }}}};

	std::array<LauncherButton, 2> m_communityOptions = {
		{{"Report an Issue", [this]() { m_controller.ReportIssue(); }}, {"Rate the Engine", [this]() { m_controller.RateEngine(); }}}};

public:
	LauncherLayer(ProjectController& controller) : Layer("Launcher"), m_controller(controller)
	{
	}

	void OnAttach() override
	{
		Elevate::SetDarkTheme();

		m_elevateIcon = Elevate::Texture::CreateFromFile("content://Textures/Elevate.png");
		m_createTexture = Elevate::Texture::CreateFromFile("content://Textures/add-files.png");
		m_voidTexture = Elevate::Texture::CreateFromFile("content://Textures/void.png");
		m_projectThumbnailPlaceholder = Elevate::Texture::CreateFromFile("content://Textures/project-thumbnail.png");

		ImGuiIO& io = ImGui::GetIO();
		const std::string fontPath = Elevate::PathResolver::Resolve("content://Fonts/OpenSans_SemiCondensed-SemiBold.ttf").string();
		m_defaultFont = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 18.0f);
		m_headerFont = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 28.0f);
		m_subHeaderFont = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 23.0f);
		m_bigFont = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 40.0f);
	}

	void OnUpdate() override
	{
		m_controller.UpdateLoading();
	}

	void OnImGuiRender() override
	{
		ImGui::PushFont(m_defaultFont);

		ImGuiViewport* viewport = ImGui::GetMainViewport();

		ImGui::SetNextWindowPos(viewport->Pos);
		ImGui::SetNextWindowSize(viewport->Size);

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));

		ImGui::Begin("Fullscreen Window", nullptr,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
				ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoNavFocus);

		const bool fileDialogOpen = Elevate::FileDialog::IsOpen();

		ImGui::BeginDisabled(fileDialogOpen);

		const float targetAlpha = fileDialogOpen ? 0.45f : 0.0f;
		const float fadeSpeed = 5.0f;

		m_fileDialogFade = std::lerp(m_fileDialogFade, targetAlpha, 1.0f - std::exp(-fadeSpeed * ImGui::GetIO().DeltaTime));

		if (m_fileDialogFade > 0.005f)
		{
			ImGuiViewport* viewport = ImGui::GetMainViewport();

			ImGui::GetForegroundDrawList()->AddRectFilled(viewport->Pos, ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y),
				ImGui::GetColorU32(ImVec4(0.0f, 0.0f, 0.0f, m_fileDialogFade)));
		}

		// Display the loading indicator if necessary
		if (m_controller.IsLoading() && !ImGui::IsPopupOpen("loading"))
		{
			ImGui::OpenPopup("loading");
		}

		ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImGui::GetColorU32(ImGuiCol_FrameBg));
		ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
		if (ImGui::BeginPopupModal("loading", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
		{
			ImVec2 avail = ImGui::GetContentRegionAvail();
			ImVec2 pos = ImGui::GetCursorScreenPos();
			static constexpr float spinnerRadius = 15.0f;

			ImGui::Dummy(ImVec2(spinnerRadius * 3, spinnerRadius * 3));

			ImGui::SetCursorScreenPos(ImVec2(pos.x + avail.x / 2 - spinnerRadius, pos.y + avail.y / 2 - spinnerRadius));
			ImGui::ProgressBar(-1.0f, ImVec2(spinnerRadius * 2.0f, spinnerRadius * 2.0f), "");

			if (!m_controller.IsLoading())
			{
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(3);

		ImGui::BeginChild("Header", ImVec2(0, headerHeight), true);
		{
			DrawHeader();
		}
		ImGui::EndChild();

		ImGui::SetCursorPos(ImVec2(0, headerHeight));
		ImGui::BeginChild("Sidebar", ImVec2(sidebarWidth, -1), true);
		{
			DrawSidebar();
		}
		ImGui::EndChild();

		ImGui::SetCursorPos(ImVec2(sidebarWidth + padding, headerHeight + padding));
		ImGui::BeginChild("Content", ImVec2(-1, -1), false);
		{
			DrawNotifications();
			DrawContent();
		}
		ImGui::EndChild();

		ImGui::EndDisabled();
		ImGui::End();
		ImGui::PopStyleVar();
		ImGui::PopFont();
	}

	void DrawHeader()
	{
		float iconWidth = m_elevateIcon->GetWidth() * (headerHeight / m_elevateIcon->GetHeight());
		ImGui::Image((ImTextureID)m_elevateIcon->GetNativeHandle(), ImVec2(iconWidth, headerHeight));
	}

	void DrawButtonList(std::span<const LauncherButton> buttons, float buttonWidth, float buttonHeight)
	{
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
		for (LauncherButton button : buttons)
		{
			if (ImGui::Button(button.first.c_str(), ImVec2(buttonWidth, buttonHeight)))
			{
				button.second();
			}
		}
		ImGui::PopStyleVar();
	}

	void DrawSidebar()
	{
		ImGui::SeparatorText("Projects");
		DrawButtonList(m_projectOptions, sidebarWidth, sidebarButtonHeight);
		ImGui::Dummy(ImVec2(sidebarWidth, padding));

		ImGui::SeparatorText("Learn");
		DrawButtonList(m_learningOptions, sidebarWidth, sidebarButtonHeight);

		ImGui::SeparatorText("Community");
		DrawButtonList(m_communityOptions, sidebarWidth, sidebarButtonHeight);
	}

	void SetButtonColor(ImVec4 baseColor)
	{
		ImVec4 borderColor = ImVec4(std::min(baseColor.x + 0.15f, 1.0f), std::min(baseColor.y + 0.15f, 1.0f), std::min(baseColor.z + 0.15f, 1.0f), 1.0f);

		ImVec4 hoverColor = ImVec4(baseColor.x + 0.08f, baseColor.y + 0.08f, baseColor.z + 0.08f, 1.0f);
		ImVec4 activeColor = ImVec4(baseColor.x - 0.1f, baseColor.y - 0.1f, baseColor.z - 0.1f, 1.0f);

		ImGui::PushStyleColor(ImGuiCol_Button, baseColor);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hoverColor);
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, activeColor);

		ImGui::PushStyleColor(ImGuiCol_Border, borderColor);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.2f);
	}

	void PopButtonColor()
	{
		ImGui::PopStyleColor(4);
		ImGui::PopStyleVar(1);
	}

	void SetButtonColorOutlined(ImVec4 baseColor)
	{
		ImVec4 bg = baseColor;
		bg.w = 0.1f;
		ImVec4 hover = baseColor;
		hover.w = 0.25f;
		ImVec4 active = baseColor;
		active.w = 0.4f;

		ImGui::PushStyleColor(ImGuiCol_Button, bg);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hover);
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, active);

		ImGui::PushStyleColor(ImGuiCol_Border, baseColor);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
	}

	void PopButtonColorOutlined()
	{
		ImGui::PopStyleColor(4);
		ImGui::PopStyleVar(1);
	}

	void PushInputStyle()
	{
		ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, Color::Accent);

		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(padding, padding));
	}

	void PopInputStyle()
	{
		ImGui::PopStyleColor(1);
		ImGui::PopStyleVar(3);
	}

	static ImVec4 WithAlpha(ImVec4 color, float alpha)
	{
		color.w = alpha;
		return color;
	}

	void PushPopupStyle()
	{
		// Make popups feel like the input surface they open from.
		ImGui::PushStyleColor(ImGuiCol_PopupBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
		ImGui::PushStyleColor(ImGuiCol_Header, WithAlpha(Color::Accent, 0.35f));
		ImGui::PushStyleColor(ImGuiCol_HeaderHovered, WithAlpha(Color::Accent, 0.55f));
		ImGui::PushStyleColor(ImGuiCol_HeaderActive, WithAlpha(Color::Accent, 0.75f));

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padding, padding));
		ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 5.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.0f);
	}

	void PopPopupStyle()
	{
		ImGui::PopStyleVar(3);
		ImGui::PopStyleColor(4);
	}

	void PushInputButtonStyle()
	{
		// Buttons normally use Button colors, while input fields use FrameBg.
		// Mirror FrameBg so a button reads as part of the same input surface.
		ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_FrameBgHovered));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImGui::GetStyleColorVec4(ImGuiCol_FrameBgActive));
	}

	void PopInputButtonStyle()
	{
		ImGui::PopStyleColor(3);
	}

	void PushComboStyle()
	{
		// BeginCombo paints its arrow area with Button colors.
		PushInputButtonStyle();
		PushPopupStyle();
	}

	void PopComboStyle()
	{
		PopPopupStyle();
		PopInputButtonStyle();
	}

	// Content panel drawing
	void DrawProjectCreationMenu()
	{
		static float constexpr footerHeight = sidebarButtonHeight + (padding * 2);
		static ProjectCreationProps props;
		static int selectedTemplate = 0;
		static bool areTemplatesLoaded = false;
		static std::vector<ProjectTemplate> templates;

		if (!areTemplatesLoaded)
		{
			templates = m_controller.GetProjectTemplates();
			areTemplatesLoaded = true;
		}

		if (templates.empty())
		{
			ImGui::PushFont(m_headerFont);
			ImGui::Text("Create a New Project");
			ImGui::Separator();
			ImGui::PopFont();
			ImGui::NewLine();

			ImGui::GetWindowDrawList()->ChannelsSplit(2);
			ImGui::GetWindowDrawList()->ChannelsSetCurrent(1);

			ImVec2 startPos = ImGui::GetCursorScreenPos();
			startPos = ImVec2(startPos.x + padding * 2, startPos.y);

			float availWidth = ImGui::GetContentRegionAvail().x - padding;

			ImGui::Dummy(ImVec2(0, padding * 6));

			const char* emptyText = "No project templates found.";
			ImGui::PushFont(m_bigFont);
			ImVec2 textSize = ImGui::CalcTextSize(emptyText);
			ImVec2 pos = ImGui::GetCursorPos();
			ImGui::SetCursorPos(ImVec2(pos.x + (availWidth - textSize.x) / 2.0f, pos.y + padding));

			ImGui::TextColored(Color::Orange, "%s", emptyText);
			ImGui::PopFont();

			const char* emptyInstruction = "Please add a template to your engine path...";
			pos = ImGui::GetCursorPos();
			textSize = ImGui::CalcTextSize(emptyInstruction);
			ImGui::SetCursorPos(ImVec2(pos.x + (availWidth - textSize.x) / 2.0f, pos.y + padding));
			ImGui::TextDisabled("%s", emptyInstruction);

			ImGui::Dummy(ImVec2(0, padding));

			pos = ImGui::GetCursorPos();
			ImGui::SetCursorPos(ImVec2(pos.x + (availWidth - sidebarWidth) / 2.0f, pos.y + padding));
			SetButtonColor(Color::Accent);
			LauncherButton backButton = {"Go Back", [this]() { m_controller.SetActiveTab(LauncherTab::ProjectList); }};
			DrawButtonList(std::span(&backButton, 1), sidebarWidth, sidebarButtonHeight);
			PopButtonColor();

			ImGui::Dummy(ImVec2(0, padding * 6));

			ImVec4 warningBg = Color::Orange;
			warningBg.w = 0.15f;

			ImGui::GetWindowDrawList()->ChannelsSetCurrent(0);
			ImVec2 endPos = ImVec2(startPos.x + availWidth - padding * 4, ImGui::GetCursorScreenPos().y + padding * 2);
			ImGui::GetWindowDrawList()->AddRectFilled(startPos, endPos, ImGui::GetColorU32(warningBg), 5.0f);
			ImGui::GetWindowDrawList()->AddRect(startPos, endPos, ImGui::GetColorU32(Color::Orange), 5.0f);
			ImGui::GetWindowDrawList()->ChannelsMerge();

			return;
		}

		LauncherButton cancelButton = {"Cancel", [this]() { m_controller.SetActiveTab(LauncherTab::ProjectList); }};

		LauncherButton createButton = {"Create", [this]()
			{
				if (m_controller.CreateNewProject(props))
				{
					props = ProjectCreationProps();
				}
			}};

		ImGui::PushFont(m_headerFont);
		ImGui::Text("Create a New Project");
		ImGui::Separator();
		ImGui::PopFont();

		PushInputStyle();
		ImGuiTableFlags flags = ImGuiTableFlags_NoSavedSettings | ImGuiTableFlags_BordersInnerV;
		if (ImGui::BeginTable("CreationLayout", 2, flags))
		{
			ImGui::TableSetupColumn("Project Informations", ImGuiTableColumnFlags_WidthStretch, 0.6f);
			ImGui::TableSetupColumn("Template", ImGuiTableColumnFlags_WidthStretch, 0.4f);
			ImGui::TableNextRow();

			// Project Configuration
			ImGui::TableSetColumnIndex(0);
			ImGui::NewLine();

			float buttonSize = 30.0f;
			float spacing = ImGui::GetStyle().ItemSpacing.x;
			ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x - spacing);

			// Project form
			ImGui::Text("Project Name");
			ImGui::InputText("##ProjectName", &props.Name);
			ImGui::NewLine();
			ImGui::Text("Project Path");
			ImVec2 btnPos = ImGui::GetCursorPos();
			ImGui::BeginDisabled();
			ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x - buttonSize - spacing);
			ImGui::InputText("##ProjectPath", &props.Path);
			ImGui::PopItemWidth();
			ImGui::EndDisabled();
			ImGui::SetCursorPos(ImVec2(btnPos.x + ImGui::GetContentRegionAvail().x - buttonSize - spacing, btnPos.y));
			ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
			PushInputButtonStyle();
			if (ImGui::Button("..."))
			{
				Elevate::FileDialog::RequestSelectFolder("Select a directory", ".");
			}
			PopInputButtonStyle();
			ImGui::PopStyleVar();

			std::string selectedPath;
			if (Elevate::FileDialog::DisplayAndGetResult(selectedPath))
			{
				props.Path = selectedPath;
			}

			if (!props.Path.empty())
			{
				ImGui::Dummy(ImVec2(padding, padding / 2.0f));
				ImGui::BeginDisabled();
				ImGui::Dummy(ImVec2(padding / 4.0f, 1.0f));
				ImGui::SameLine();
				ImGui::TextWrapped("Full path : %s", std::string(props.Path + "/" + props.Name).c_str());
				ImGui::EndDisabled();
			}

			const char* templateLabel = templates[selectedTemplate].Name.c_str();
			ImGui::NewLine();

			// Force the TemplatePath to be the first template path on the list.
			if (props.TemplatePath.empty() || props.TemplatePath == ".")
			{
				props.TemplatePath = templates[selectedTemplate].Path;
			}

			ImGui::Text("Template");
			PushComboStyle();
			if (ImGui::BeginCombo("##templateSelection", templateLabel))
			{
				for (int i = 0; i < templates.size(); i++)
				{
					const bool isSelected = (selectedTemplate == i);
					if (ImGui::Selectable(templates[i].Name.c_str(), isSelected))
					{
						props.TemplatePath = templates[i].Path;
						selectedTemplate = i;
					}

					if (isSelected)
					{
						ImGui::SetItemDefaultFocus();
					}
				}
				ImGui::EndCombo();
			}
			PopComboStyle();
			ImGui::PopItemWidth();

			ImGui::Dummy(ImVec2(ImGui::GetColumnWidth(), ImGui::GetContentRegionAvail().y - footerHeight - padding));

			// Template Preview
			ImGui::TableSetColumnIndex(1);
			ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, ImGui::GetColorU32(ImGuiCol_FrameBg));

			ImGui::PushFont(m_subHeaderFont);
			ImGui::Text("%s", templates[selectedTemplate].Name.c_str());
			ImGui::Separator();
			ImGui::PopFont();

			float availWidth = ImGui::GetContentRegionAvail().x - padding;
			float textureSize = (availWidth) / 3;
			ImVec2 pos = ImGui::GetCursorScreenPos();
			if (templates[selectedTemplate].Thumbnail)
			{
				ImVec2 p_min = ImVec2(pos.x + (availWidth - textureSize) / 2.0f, pos.y + padding);
				ImVec2 p_max = ImVec2(p_min.x + textureSize, p_min.y + textureSize);
				ImGui::GetWindowDrawList()->AddImageRounded(
					(ImTextureID)templates[selectedTemplate].Thumbnail->GetNativeHandle(), p_min, p_max, ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 5.0f);
				ImGui::GetWindowDrawList()->AddRect(p_min, p_max, ImGui::GetColorU32(ImGuiCol_Border), 5.0f, 0, 1.5f);
				ImGui::SetCursorScreenPos(ImVec2(pos.x, p_max.y + padding));
			}
			ImGui::SeparatorText("Template Description");
			ImGui::TextWrapped("%s", templates[selectedTemplate].Desription.c_str());
			ImGui::SeparatorText("Template Path");
			ImGui::TextWrapped("%s", templates[selectedTemplate].Path.c_str());
			ImGui::EndTable();
		}

		// Buttons at the bottom
		ImGui::SetCursorPosY(ImGui::GetWindowHeight() - footerHeight - padding);
		ImGui::Separator();
		ImGui::SetCursorPosY(ImGui::GetWindowHeight() - footerHeight - padding);

		ImGui::Dummy(ImVec2(sidebarWidth, padding));
		SetButtonColorOutlined(Color::Red);
		DrawButtonList(std::span(&cancelButton, 1), sidebarWidth, sidebarButtonHeight);
		PopButtonColorOutlined();

		ImGui::SameLine();
		ImGui::Dummy(ImVec2(padding, sidebarButtonHeight));
		ImGui::SameLine();

		SetButtonColor(Color::Green);
		DrawButtonList(std::span(&createButton, 1), sidebarWidth, sidebarButtonHeight);
		PopButtonColor();
		ImGui::Dummy(ImVec2(sidebarWidth, padding));

		PopInputStyle();
	}

	static float BadgeHeight()
	{
		return ImGui::GetTextLineHeight() + 8.0f;
	}

	static float BadgeWidth(const std::string& text)
	{
		return ImGui::CalcTextSize(text.c_str()).x + 16.0f;
	}

	static void DrawBadge(const std::string& text, ImVec4 color, float& x, float y)
	{
		const float width = BadgeWidth(text);
		const float height = BadgeHeight();
		const ImVec2 min(x, y);
		const ImVec2 max(x + width, y + height);

		ImVec4 bg = color;
		bg.w *= 0.18f;
		ImVec4 border = color;
		border.w *= 0.6f;
		ImVec4 textColor = color;
		textColor.w = std::min(1.0f, textColor.w * 0.95f);

		ImGui::GetWindowDrawList()->AddRectFilled(min, max, ImGui::GetColorU32(bg), 10.0f);
		ImGui::GetWindowDrawList()->AddRect(min, max, ImGui::GetColorU32(border), 10.0f, 0, 1.0f);
		ImGui::GetWindowDrawList()->AddText(ImVec2(min.x + 8.0f, min.y + 4.0f), ImGui::GetColorU32(textColor), text.c_str());

		x = max.x + 8.0f;
	}

	static int ParseTimestampPart(const std::string& text, size_t offset, size_t count)
	{
		if (offset + count > text.size())
		{
			return -1;
		}

		int result = 0;
		const char* begin = text.data() + offset;
		const char* end = begin + count;
		const auto [ptr, ec] = std::from_chars(begin, end, result);
		return (ec == std::errc{} && ptr == end) ? result : -1;
	}

	// chrono's time_zone/utc_clock APIs are unavailable in libc++ 18 and Emscripten,
	// so convert the serialized UTC timestamp with portable civil-date arithmetic.
	static long long DaysFromCivil(int year, unsigned month, unsigned day)
	{
		// Howard Hinnant's civil-date algorithm; returns days since 1970-01-01.
		year -= month <= 2;
		const int era = (year >= 0 ? year : year - 399) / 400;
		const unsigned yearOfEra = static_cast<unsigned>(year - era * 400);
		const int shiftedMonth = static_cast<int>(month) + (month > 2 ? -3 : 9);
		const unsigned dayOfYear = static_cast<unsigned>((153 * shiftedMonth + 2) / 5) + day - 1;
		const unsigned dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
		return static_cast<long long>(era) * 146097 + static_cast<long long>(dayOfEra) - 719468;
	}

	static bool ToLocalTm(std::time_t time, std::tm& out)
	{
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
		return localtime_s(&out, &time) == 0;
#else
		return localtime_r(&time, &out) != nullptr;
#endif
	}

	static std::string FormatTmDate(const std::tm& value)
	{
		return std::format("{:04d}-{:02d}-{:02d}", value.tm_year + 1900, value.tm_mon + 1, value.tm_mday);
	}

	static std::string FormatTmTime(const std::tm& value)
	{
		return std::format("{:02d}:{:02d}", value.tm_hour, value.tm_min);
	}

	static std::string FormatLastOpened(const std::string& value)
	{
		if (value.empty())
		{
			return "Never";
		}

		std::string date = value.substr(0, std::min<size_t>(10, value.size()));
		std::string time = value.size() >= 16 ? value.substr(11, 5) : "";

		if (value.size() >= 16 && (value[10] == 'T' || value[10] == ' '))
		{
			const int year = ParseTimestampPart(value, 0, 4);
			const int month = ParseTimestampPart(value, 5, 2);
			const int day = ParseTimestampPart(value, 8, 2);
			const int hour = ParseTimestampPart(value, 11, 2);
			const int minute = ParseTimestampPart(value, 14, 2);
			const int second = value.size() >= 19 ? ParseTimestampPart(value, 17, 2) : 0;

			if (year >= 1900 && month >= 1 && month <= 12 && day >= 1 && day <= 31 && hour >= 0 && hour <= 23 && minute >= 0 && minute <= 59 && second >= 0 &&
				second <= 59)
			{
				const long long utcSeconds =
					DaysFromCivil(year, static_cast<unsigned>(month), static_cast<unsigned>(day)) * 86400 + hour * 3600 + minute * 60 + second;

				std::tm local{};
				if (ToLocalTm(static_cast<std::time_t>(utcSeconds), local))
				{
					date = FormatTmDate(local);
					time = FormatTmTime(local);
				}
			}
		}

		const std::time_t now = std::time(nullptr);
		std::tm todayTm{};
		std::tm yesterdayTm{};
		std::string today;
		std::string yesterday;
		if (ToLocalTm(now, todayTm))
		{
			today = FormatTmDate(todayTm);
			if (ToLocalTm(now - static_cast<std::time_t>(86400), yesterdayTm))
			{
				yesterday = FormatTmDate(yesterdayTm);
			}
		}

		if (date == today)
		{
			return "Today at " + time;
		}
		if (date == yesterday)
		{
			return "Yesterday at " + time;
		}
		if (!time.empty())
		{
			return date + " at " + time;
		}
		return value;
	}

	std::shared_ptr<Elevate::Texture> GetProjectThumbnail(const Project& project)
	{
		if (!project.IsValid)
		{
			return nullptr;
		}

		const std::filesystem::path projectDir = std::filesystem::path(project.Path) / project.Name;
		static constexpr std::array<const char*, 3> thumbnailFiles = {
			"UserSettings/Thumbnail.png",
			"thumbnail.png",
			"thumbnail.jpg",
		};

		for (const char* fileName : thumbnailFiles)
		{
			const std::filesystem::path thumbnailPath = projectDir / fileName;
			if (!std::filesystem::exists(thumbnailPath))
			{
				continue;
			}

			const std::string path = thumbnailPath.string();
			auto [it, inserted] = m_projectThumbnails.try_emplace(path, nullptr);
			if (inserted || !it->second)
			{
				it->second = Elevate::Texture::CreateFromFile(path);
			}
			return it->second;
		}

		return nullptr;
	}

	void DrawProject(const Project& project)
	{
		ImVec2 pos = ImGui::GetCursorScreenPos();
		float maxWidth = ImGui::GetContentRegionAvail().x - padding;
		ImVec4 textColor = project.IsValid ? Color::White : Color::Orange;

		const float baseThumbnailSize = 72.0f;
		float thumbnailSize = baseThumbnailSize;
		const float thumbnailLeft = pos.x + padding;
		const float thumbnailRight = thumbnailLeft + baseThumbnailSize;

		ImGui::PushID(std::string("project" + std::to_string(project.Id)).c_str());
		ImDrawList* drawList = ImGui::GetWindowDrawList();
		drawList->ChannelsSplit(2);
		drawList->ChannelsSetCurrent(1);

		const float optionButtonSize = 32.0f;
		const float textLeft = thumbnailRight + padding;
		const float textRight = pos.x + maxWidth - optionButtonSize - padding * 2.0f;
		const float windowX = ImGui::GetWindowPos().x;

		ImGui::SetCursorScreenPos(ImVec2(textLeft, pos.y + padding));
		ImGui::PushTextWrapPos(textRight - windowX);
		ImGui::TextColored(textColor, "%s", project.Name.c_str());
		ImGui::PopTextWrapPos();

		ImGui::SetCursorScreenPos(ImVec2(textLeft, ImGui::GetCursorScreenPos().y));
		ImGui::PushTextWrapPos(textRight - windowX);
		ImGui::TextDisabled("%s", project.Path.c_str());
		ImGui::PopTextWrapPos();

		const std::string lastOpened = FormatLastOpened(project.LastOpened);
		const std::string wwiseBadge = project.UsesWwise ? "Wwise" : "No Wwise";
		float badgeX = textLeft;
		float badgeY = ImGui::GetCursorScreenPos().y + 4.0f;

		ImVec4 mutedBadgeColor = Color::White;
		mutedBadgeColor.w = 0.55f;

		DrawBadge(lastOpened, Color::Slate, badgeX, badgeY);
		DrawBadge(wwiseBadge, project.UsesWwise ? Color::Green : mutedBadgeColor, badgeX, badgeY);
		if (!project.IsValid)
		{
			DrawBadge("Missing", Color::Orange, badgeX, badgeY);
		}

		const float badgeBottom = badgeY + BadgeHeight();
		const float contentHeight = badgeBottom - pos.y;
		const float verticalInset = std::max(padding, contentHeight - thumbnailSize);
		thumbnailSize = contentHeight - verticalInset;
		const float height = contentHeight + verticalInset;

		// Draw an invisible button to have a button like behavior
		const ImVec2 cardMin = pos;
		const ImVec2 cardMax(pos.x + maxWidth, pos.y + height);
		const float cardActionWidth = maxWidth - optionButtonSize - padding * 2.0f;
		ImGui::SetCursorScreenPos(cardMin);
		ImGui::InvisibleButton("##ProjectCard", ImVec2(cardActionWidth, height));
		const bool clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
		const bool hovered = !Elevate::FileDialog::IsOpen() && ImGui::IsMouseHoveringRect(cardMin, cardMax);

		const ImVec2 thumbnailMin(thumbnailLeft, pos.y + verticalInset);
		const ImVec2 thumbnailMax(thumbnailLeft + thumbnailSize, badgeBottom);

		std::shared_ptr<Elevate::Texture> projectThumbnail = GetProjectThumbnail(project);
		Elevate::Texture* thumbnailTexture = (projectThumbnail && projectThumbnail->IsTextureLoaded())
												 ? projectThumbnail.get()
												 : (m_projectThumbnailPlaceholder ? m_projectThumbnailPlaceholder.get() : m_createTexture.get());

		ImVec2 uvMin(0.0f, 0.0f);
		ImVec2 uvMax(1.0f, 1.0f);
		if (thumbnailTexture && thumbnailTexture->GetWidth() > 0 && thumbnailTexture->GetHeight() > 0)
		{
			const float imageAspect = static_cast<float>(thumbnailTexture->GetWidth()) / static_cast<float>(thumbnailTexture->GetHeight());
			const float boxAspect = (thumbnailMax.x - thumbnailMin.x) / (thumbnailMax.y - thumbnailMin.y);

			if (imageAspect > boxAspect)
			{
				const float visible = boxAspect / imageAspect;
				uvMin.x = (1.0f - visible) * 0.5f;
				uvMax.x = 1.0f - uvMin.x;
			}
			else
			{
				const float visible = imageAspect / boxAspect;
				uvMin.y = (1.0f - visible) * 0.5f;
				uvMax.y = 1.0f - uvMin.y;
			}
		}

		if (thumbnailTexture)
		{
			drawList->AddImageRounded((ImTextureID)thumbnailTexture->GetNativeHandle(), thumbnailMin, thumbnailMax, uvMin, uvMax, IM_COL32_WHITE, 12.0f);
		}
		drawList->AddRect(thumbnailMin, thumbnailMax, ImGui::GetColorU32(ImGuiCol_Border), 12.0f, 0, 1.0f);

		ImGui::SetCursorScreenPos(ImVec2(pos.x + maxWidth - optionButtonSize - padding, pos.y + (height - optionButtonSize) / 2));
		ImVec2 optionsButtonPos = ImGui::GetCursorScreenPos();
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);

		if (ImGui::Button("...", ImVec2(optionButtonSize, optionButtonSize)))
		{
			ImGui::OpenPopup("ProjectContextMenu");
		}
		ImGui::PopStyleVar();
		drawList->AddRect(
			optionsButtonPos, ImVec2(optionsButtonPos.x + optionButtonSize, optionsButtonPos.y + optionButtonSize), ImGui::GetColorU32(ImGuiCol_Border), 5.0f);

		PushPopupStyle();
		if (ImGui::BeginPopup("ProjectContextMenu"))
		{
			if (ImGui::MenuItem("Remove From List"))
			{
				m_controller.RemoveProjectFromList(project.Id);
			}
			ImGui::EndPopup();
		}
		PopPopupStyle();

		drawList->ChannelsSetCurrent(0);
		const ImVec4 backgroundColor = ImGui::GetStyleColorVec4(hovered ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg);
		const ImVec4 borderColor = ImGui::GetStyleColorVec4(hovered ? ImGuiCol_Border : ImGuiCol_Border);
		drawList->AddRectFilled(cardMin, cardMax, ImGui::GetColorU32(backgroundColor), 12.0f);
		drawList->AddRect(cardMin, cardMax, ImGui::GetColorU32(borderColor), 12.0f, 0, hovered ? 1.5f : 1.0f);
		drawList->ChannelsMerge();

		if (clicked && project.IsValid)
		{
			m_controller.OpenProject(project.Id);
		}

		ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + height + padding));
		ImGui::Dummy(ImVec2(0.0f, 0.0f));
		ImGui::PopID();
	}

	void DrawProjectList()
	{
		LauncherButton createProjectButton = {"New Project", [this]() { m_controller.SetActiveTab(LauncherTab::ProjectCreation); }};
		LauncherButton addProjectButton = {"Add from disk", [this]() { Elevate::FileDialog::RequestSelectFolder("Select a project directory", "."); }};

		// If we just selected a path for a new project on disk
		std::string selectedPath;
		if (Elevate::FileDialog::DisplayAndGetResult(selectedPath))
		{
			if (!selectedPath.empty())
			{
				m_controller.AddProjectFromDisk(selectedPath);
			}
		}

		ImGui::PushFont(m_headerFont);
		ImGui::Text("Open a Project");
		ImGui::PopFont();

		ImGui::Separator();

		SetButtonColor(Color::Green);
		DrawButtonList(std::span(&createProjectButton, 1), sidebarWidth, sidebarButtonHeight);
		PopButtonColor();

		ImGui::SameLine();

		SetButtonColor(Color::Accent);
		DrawButtonList(std::span(&addProjectButton, 1), sidebarWidth, sidebarButtonHeight);
		PopButtonColor();

		ImGui::Separator();
		ImGui::NewLine();

		const auto& projects = m_controller.GetProjectList();
		if (projects.empty())
		{
			ImGui::GetWindowDrawList()->ChannelsSplit(2);
			ImGui::GetWindowDrawList()->ChannelsSetCurrent(1);

			ImVec2 startPos = ImGui::GetCursorScreenPos();
			startPos = ImVec2(startPos.x + padding * 2, startPos.y);

			float availWidth = ImGui::GetContentRegionAvail().x - padding;
			float textureSize = (availWidth) / 3;

			ImVec2 pos = ImGui::GetCursorPos();
			ImGui::SetCursorPos(ImVec2(pos.x + (availWidth - textureSize) / 2.0f, pos.y + padding * 4));
			ImGui::Image((ImTextureID)m_voidTexture->GetNativeHandle(), ImVec2(textureSize, textureSize));

			const char* emptyListText = "No project yet.";
			ImGui::PushFont(m_bigFont);
			ImVec2 textSize = ImGui::CalcTextSize(emptyListText);
			pos = ImGui::GetCursorPos();
			ImGui::SetCursorPos(ImVec2(pos.x + (availWidth - textSize.x) / 2.0f, pos.y + padding));
			ImGui::Text("%s", emptyListText);
			ImGui::GetIO().FontGlobalScale = 1.0f;
			ImGui::PopFont();

			const char* emptyListInstruction = "Start by creating a new project...";
			pos = ImGui::GetCursorPos();
			textSize = ImGui::CalcTextSize(emptyListInstruction);
			ImGui::SetCursorPos(ImVec2(pos.x + (availWidth - textSize.x) / 2.0f, pos.y + padding));
			ImGui::TextDisabled("%s", emptyListInstruction);

			pos = ImGui::GetCursorPos();
			ImGui::SetCursorPos(ImVec2(pos.x + (availWidth - sidebarWidth) / 2.0f, pos.y + padding));
			SetButtonColor(Color::Accent);
			LauncherButton cancelButton = {"Create Project", [this]() { m_controller.SetActiveTab(LauncherTab::ProjectCreation); }};
			DrawButtonList(std::span(&cancelButton, 1), sidebarWidth, sidebarButtonHeight);
			PopButtonColor();

			// Draw the background rect underneath
			ImGui::GetWindowDrawList()->ChannelsSetCurrent(0);
			ImVec2 endPos = ImVec2(startPos.x + availWidth - padding * 4, ImGui::GetCursorScreenPos().y + padding * 2);
			ImGui::GetWindowDrawList()->AddRectFilled(startPos, endPos, ImGui::GetColorU32(ImGuiCol_FrameBg), 5.0f);
			ImGui::GetWindowDrawList()->AddRect(startPos, endPos, ImGui::GetColorU32(ImGuiCol_Border), 5.0f);
			ImGui::GetWindowDrawList()->ChannelsMerge();
		}
		else
		{
			for (const auto& project : projects)
			{
				DrawProject(project);
			}
		}
	}

	void DrawSettings()
	{
	}

	void DrawNotifications()
	{
		auto& notifications = m_controller.GetNotifications();

		for (const auto& notification : notifications)
		{
			ImVec2 pos = ImGui::GetCursorScreenPos();
			const std::string& text = notification.Message;

			ImVec4 color;
			switch (notification.Type)
			{
			case Notification::MsgType::Success:
				color = Color::Green;
				break;
			case Notification::MsgType::Info:
				color = Color::Accent;
				break;
			case Notification::MsgType::Warning:
				color = Color::Orange;
				break;
			case Notification::MsgType::Error:
				color = Color::Red;
				break;
			}
			ImVec4 backgroundColor = color;
			backgroundColor.w = 0.15f;

			float maxWidth = ImGui::GetContentRegionAvail().x - padding;
			float maxTextWidth = maxWidth - closeButtonSize - padding;
			ImVec2 size = ImGui::CalcTextSize(text.c_str(), nullptr, false, maxTextWidth);
			ImGui::PushID(notification.Id);
			float rectHeight = size.y + 2 * padding;
			ImGui::GetWindowDrawList()->AddRectFilled(pos, ImVec2(pos.x + maxWidth, pos.y + rectHeight), ImGui::GetColorU32(backgroundColor), 5.0f);
			ImGui::GetWindowDrawList()->AddRect(pos, ImVec2(pos.x + maxWidth, pos.y + rectHeight), ImGui::GetColorU32(color), 5.0f);

			// Draw the close button
			float closeButtonY = pos.y + (rectHeight - closeButtonSize) / 2.0f;
			ImGui::SetCursorScreenPos(ImVec2(pos.x + maxWidth - closeButtonSize - padding, closeButtonY));
			ImVec2 closeButtonPos = ImGui::GetCursorScreenPos();
			ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
			if (ImGui::Button("x", ImVec2(closeButtonSize, closeButtonSize)))
			{
				m_controller.RemoveNotification(notification.Id);
			}
			ImGui::PopStyleVar(2);
			ImGui::GetWindowDrawList()->AddRect(
				closeButtonPos, ImVec2(closeButtonPos.x + closeButtonSize, closeButtonPos.y + closeButtonSize), ImGui::GetColorU32(ImGuiCol_Border), 5.0f);

			const float lineHeight = ImGui::GetTextLineHeight();
			const float fontSize = ImGui::GetFontSize();
			const float dotRadius = 3.5f;

			ImVec2 textPos(pos.x + padding, pos.y + padding);
			float textOffsetY = (lineHeight - fontSize) * 0.5f;

			ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(textPos.x + dotRadius, textPos.y + lineHeight * 0.5f), dotRadius, ImGui::GetColorU32(color));

			ImGui::SetCursorScreenPos(ImVec2(textPos.x + dotRadius * 2 + padding, textPos.y + textOffsetY));

			ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + maxWidth - padding * 4 - closeButtonSize);
			ImGui::TextUnformatted(text.c_str());
			ImGui::PopTextWrapPos();

			ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + rectHeight + padding));
			ImGui::Dummy(ImVec2(0.0f, 0.0f));
			ImGui::PopID();
		}
	}

	void DrawContent()
	{
		switch (m_controller.GetActiveTab())
		{
		case LauncherTab::ProjectCreation:
			DrawProjectCreationMenu();
			break;
		case LauncherTab::ProjectList:
			DrawProjectList();
			break;
		case LauncherTab::Settings:
			DrawSettings();
			break;
		default:
			return;
		}
	}
};

class LauncherApp : public Elevate::Application
{
public:
	LauncherApp() : m_controller(m_manager)
	{
	}
	~LauncherApp() = default;

	void OnCreateLayers() override
	{
		PushLayer(new LauncherLayer(m_controller));
	}

private:
	ProjectManager m_manager;
	ProjectController m_controller;
};

Elevate::Application* Elevate::CreateApplication()
{
	return new LauncherApp();
}