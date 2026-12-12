module;

#include <memory>

export module Elevate.Editor.Commands.GameobjectCommand;

// Core
import Elevate.Core.Scene;
import Elevate.Core.Objects;
// Editor
import Elevate.Editor.Selection;
import Elevate.Editor.Commands.Command;

export namespace Elevate::Editor
{
	class AddGameobjectCommand : public Command
	{
	private:
		std::weak_ptr<Scene> m_scene;
		std::weak_ptr<GameObject> m_object;
		std::weak_ptr<EEObject> m_previousSelection;

	public:
		AddGameobjectCommand(std::weak_ptr<Scene> scene) : m_scene(scene)
		{
		}

		void Execute() override
		{
			if (!m_scene.lock())
			{
				return;
			}

			auto object = GameObject::Create("New GameObject", m_scene.lock());

			m_previousSelection = Selection::GetSelectedObject();

			if (auto previous = m_previousSelection.lock())
			{
				std::shared_ptr<GameObject> previousGameObject = std::dynamic_pointer_cast<GameObject>(previous);
				if (previousGameObject)
				{
					object->SetParent(previousGameObject);
				}
			}

			Selection::SelectObject(object);

			m_object = object;
		}

		void Undo() override
		{
			if (auto previous = m_previousSelection.lock())
			{
				Selection::SelectObject(previous);
			}

			if (m_object.lock())
			{
				m_object.lock()->Destroy();
			}
		}
	};

	class DeleteGameobjectCommand : public Command
	{
	private:
		std::weak_ptr<GameObject> m_object;

	public:
		DeleteGameobjectCommand(std::weak_ptr<GameObject> object) : m_object(object)
		{
		}

		void Execute() override
		{
			m_object.lock()->Destroy();
		}
		void Undo() override
		{ /* TODO IMPLEMENT */
		}
	};
}