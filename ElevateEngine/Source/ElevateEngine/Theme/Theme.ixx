module;

#include "imgui.h"

export module Elevate.Theme;

export namespace Elevate
{
	enum class Theme
	{
		Dark = 0,
		Light = 1
	};

	struct EditorFonts
	{
		ImFont* Regular = nullptr;
		ImFont* Bold = nullptr;
	};

	Theme GetCurrentTheme();
	const EditorFonts& GetEditorFonts();

	void ApplyFont();
	void SetDarkTheme();
	void SetLightTheme();
}
