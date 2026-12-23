module;

#include <memory>
#include <string>

#include <glm/glm.hpp>			  // iwyu: keep
#include <glm/gtc/quaternion.hpp> // iwyu: keep

export module Elevate.Editor.Panels.ScenePanel;

#ifdef EE_EDITOR_BUILD

import Elevate.Core.Scene;
import Elevate.Editor.Commands.GameobjectCommand;
import Elevate.Editor.Panels.EditorPanel;

namespace Elevate::Editor
{
	export class ScenePanel : public EditorPanel
	{
	public:
		void OnImGuiRender() override;

	private:
		std::string GetAspectRatioText(glm::ivec2 ar);
		void FinishGizmoDrag();

	private:
		// Editor tool option
		int m_CurrentEditorTool = 7;

		// Aspect Ratio Selection
		int m_AspectRatioValue = 3;

		const glm::ivec2 s_AspectRatioSettings[5] = {{3, 2}, {4, 3}, {5, 4}, {16, 9}, {16, 10}};

		// Gizmo drag state, recorded so a whole drag becomes one undoable command
		bool m_gizmoInUse = false;
		std::weak_ptr<GameObject> m_gizmoObject;
		TransformSnapshot m_gizmoStart;
	};
}

#endif // EE_EDITOR_BUILD
