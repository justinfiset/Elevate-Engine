module;

#ifdef EE_EDITOR_BUILD

#include <set>
#include <string>
#include <memory>
#include <glm/vec4.hpp>
#include "imgui.h"

#include <ElevateEngine/Audio/Wwise/WwiseItem.h>

#endif // EE_EDITOR_BUILD

export module Elevate.Editor.Panels.Audio.WwiseBrowser;

#ifdef EE_EDITOR_BUILD

// Audio
import Elevate.Audio.Wwise.SoundEngine;
import Elevate.Audio.Wwise.WAAPI.Client;
// Editor
import Elevate.Editor.Panels.EditorPanel;
import Elevate.Editor.Message;

export namespace Elevate::Editor
{
#ifdef EE_USES_WWISE
	class WwiseBrowserPanel : public EditorPanel
	{
	private:
		enum class ExpandAction
		{
			None,
			ExpandAll,
			CollapseAll
		};

		char m_searchBuffer[128] = "";
		std::set<WwiseItemPtr> m_selectedItems;
		ExpandAction m_pendingExpandAction = ExpandAction::None;
		bool m_needsSync = false;
		double m_lastSyncCheckTime = -1.0;

	public:
		WwiseBrowserPanel() = default;
		virtual ~WwiseBrowserPanel() = default;

		void OnImGuiRender() override;

		const std::set<WwiseItemPtr>& GetSelectedItems() const
		{
			return m_selectedItems;
		}
		WwiseItemPtr GetPrimarySelectedItem() const
		{
			return m_selectedItems.empty() ? nullptr : *m_selectedItems.begin();
		}

	protected:
		void DrawTreeView(WwiseItemPtr root);
		void DrawItemsRecursive(WwiseItemPtr item);
		bool MatchesFilterOrHasMatchingDescendant(const WwiseItemPtr& item, const std::string& lowerQuery) const;

		EditorMessage GetDiskStatusText(WwiseItemPtr item);
		EditorMessage GetSoundBanksStatusText(WwiseItemPtr item);
	};
#endif // #ifdef EE_USES_WWISE
}

#endif // EE_EDITOR_BUILD