module;

export module Elevate.Editor.Panels.StatisticsPanel;

import Elevate.Editor.Panels.EditorPanel;

export namespace Elevate::Editor
{
	class StatisticsPanel : public EditorPanel
	{
	public:
		void OnImGuiRender() override;
	};
}