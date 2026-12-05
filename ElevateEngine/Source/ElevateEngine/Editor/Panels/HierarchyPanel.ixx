module;

#include <memory>

export module Elevate.Editor.Panels.HierarchyPanel;

#ifdef EE_EDITOR_BUILD

// Core
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Scene;
// Renderer
import Elevate.Renderer.Texture;
// Editor
import Elevate.Editor.Panels.EditorPanel;

export namespace Elevate::Editor
{
	class HierarchyPanel : public EditorPanel
	{
	public:
		HierarchyPanel();

		void OnImGuiRender() override;

	private:
		// Pass by value: Destroy() can remove this object from the scene root,
		// invalidating the reference stored in the hierarchy container.
		void DrawTreeHierarchy(EEObjectPtr<GameObject> object);
		void EndRename(const EEObjectPtr<GameObject>& object);

	private:
		std::shared_ptr<Texture> m_sceneTexture;
		std::shared_ptr<Texture> m_objectTexture;

		bool m_renaming = false;
		EEObjectPtr<GameObject> m_renamedObject = nullptr;
		char m_renameBuffer[256] = {0};
	};
}

#endif // EE_EDITOR_BUILD