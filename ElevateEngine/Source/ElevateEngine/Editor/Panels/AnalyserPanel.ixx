module;

#include <memory>
#include <typeindex>
#include <map>
#include <vector>

export module Elevate.Editor.Panels.AnalyserPanel;

#ifdef EE_EDITOR_BUILD

import Elevate.Core.Types.TypeLayout;
import Elevate.Core.Types.TypeRegistry;
import Elevate.Core.Types.TypeField;
import Elevate.Core.Objects.Category;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Scene;

import Elevate.Renderer.Texture;

import Elevate.Editor.Panels.EditorPanel;
import Elevate.Core.Objects.Object;

export namespace Elevate::Editor
{
	class AnalyserPanel : public EditorPanel
	{
	public:
		AnalyserPanel();
		void OnImGuiRender() override;

	private:
		void RenderSelectionToolbar(const std::shared_ptr<EEObject>& selected);
		void RenderComponent(Component* component);
		void RenderComponentLayout(const TypeLayout& layout, Component* component = nullptr);
		bool RenderField(const TypeField& field);

		// TODO MOVE SOMEWHERE ELSE !!!! (ALL THE FOLLOWING UNDERNEATH)
		struct CategoryMenu
		{
			EECategory category;
			std::vector<const TypeRegistry::Entry*> items;

			std::vector<CategoryMenu> childs;
		};
		void InsertCategory(CategoryMenu& root, const TypeRegistry::Entry& entry);
		void DrawCategoryChildren(const CategoryMenu& category, std::weak_ptr<GameObject> obj);
		void DrawCategoryMenu(const CategoryMenu& menu, std::weak_ptr<GameObject> obj);

		std::vector<std::type_index> m_alredyAddedComponents;
		std::weak_ptr<EEObject> m_previousSelection;

		std::map<Component*, const void*> m_textureCache;
		std::shared_ptr<Texture> pickerIcon;
		std::shared_ptr<Texture> noneIcon;
		std::shared_ptr<Texture> navigateToIcon;

		bool m_saveFailed = false;
		bool m_hasSavedChanges = false;
	};
}

#endif // EE_EDITOR_BUILD