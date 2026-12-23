module;

#include "imgui.h"

export module Elevate.Editor.Panels.EditorPanel;

export namespace Elevate::Editor
{
	class EditorPanel
	{
	public:
		EditorPanel() = default;
		virtual ~EditorPanel() = default;

		virtual void OnImGuiRender()
		{
			if (m_focusRequested)
			{
				ImGui::SetNextWindowFocus();
				m_focusRequested = false;
			}
		}

		virtual void OnUpdate()
		{
		}

		void RequestFocus()
		{
			m_focusRequested = true;
		}

	private:
		bool m_focusRequested = false;
	};
}