module;

#include <string>

#include <glm/glm.hpp> // iwyu: keep

export module Elevate.Editor.Panels.ScenePanel;

#ifdef EE_EDITOR_BUILD

import Elevate.Editor.Widgets.Widget;

namespace Elevate::Editor
{
	export class ScenePanel : public Widget
	{
	public:
		static void RequestFocus();
		void OnImGuiRender() override;

	private:
		static bool s_focusRequested;
		std::string GetAspectRatioText(glm::ivec2 ar);

	private:
		// Editor tool option
		int m_CurrentEditorTool = 7;

		// Aspect Ratio Selection
		int m_AspectRatioValue = 3;

		const glm::ivec2 s_AspectRatioSettings[5] =
		{
			{ 3, 2 },
			{ 4, 3 },
			{ 5, 4 },
			{ 16, 9 },
			{ 16, 10 }
		};
	};
}

#endif // EE_EDITOR_BUILD
