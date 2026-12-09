module;

#include <memory>

module Elevate.Editor.Selection;

#ifdef EE_EDITOR_BUILD

import Elevate.Editor.Layer;

namespace Elevate::Editor
{
	bool Selection::SelectObject(const EEObjectPtr<EEObject>& newSelection)
	{
		if (s_IsLocked)
		{
			return false;
		}

		if (newSelection)
		{
			s_SelectedObject = newSelection.ToWeak();
		}
		else
		{
			s_SelectedObject.reset();
		}

		return true;
	}

	bool Selection::IsSelected(const GameObject* gameObject)
	{
		return s_SelectedObject.lock().get() == gameObject;
	}

	std::weak_ptr<EEObject> Selection::GetSelectedObject()
	{
		return s_SelectedObject;
	}

	void Selection::LockSelection()
	{
		s_IsLocked = true;
	}

	void Selection::UnlockSelection()
	{
		s_IsLocked = false;
	}

	bool Selection::IsSelectionLocked()
	{
		return s_IsLocked;
	}
}

#endif
