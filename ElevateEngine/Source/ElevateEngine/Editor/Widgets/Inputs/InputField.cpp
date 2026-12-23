
module;

#include <string>
#include <algorithm>
#include <functional>

#include <imgui.h>

module Elevate.Editor.Widgets.InputField;

namespace Elevate::Editor::Widgets
{
	void InputField(const char* label, std::string& data)
	{
		ImGui::TextUnformatted(label);
		ImGui::SameLine();

		char buffer[255]{};
		std::copy_n(data.c_str(), std::min(data.size(), sizeof(buffer) - 1), buffer);

		std::string hiddenLabel = "##";
		hiddenLabel += label;

		if (ImGui::InputText(hiddenLabel.c_str(), buffer, sizeof(buffer)))
		{
			data = buffer;
		}
	}

	void InputField(const char* label, const std::string& data, const std::function<void(const std::string&)>& onChanged)
	{
		ImGui::TextUnformatted(label);
		ImGui::SameLine();

		char buffer[255]{};
		std::copy_n(data.c_str(), std::min(data.size(), sizeof(buffer) - 1), buffer);

		std::string hiddenLabel = "##";
		hiddenLabel += label;

		if (ImGui::InputText(hiddenLabel.c_str(), buffer, sizeof(buffer)))
		{
			if (onChanged)
			{
				onChanged(buffer);
			}
		}
	}
}
