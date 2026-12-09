module;

#include <memory>

export module Elevate.Editor.Selection;

import Elevate.Core.Objects.Object;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Scene;

export namespace Elevate::Editor
{
	class Selection
	{
	public:
		static bool SelectObject(const EEObjectPtr<EEObject>& newSelection);
		static std::weak_ptr<EEObject> GetSelectedObject();
		static bool IsSelected(const GameObject* gameObject);

		static void LockSelection();
		static void UnlockSelection();
		static bool IsSelectionLocked();

	private:
		static inline std::weak_ptr<EEObject> s_SelectedObject;
		static inline bool s_IsLocked = false;
	};
}