
module;

#include <memory>
#include <string>

export module Elevate.Editor.Commands.GameObjectShapeCommands;

// Core
import Elevate.Core.Scene;
import Elevate.Core.Objects;
// Renderer
import Elevate.Renderer.Models.Model;
// Editor
import Elevate.Editor.Selection;
import Elevate.Editor.Commands.Command;
import Elevate.Renderer.Meshes.Mesh;
import Elevate.Renderer.Models.Model;

export namespace Elevate::Editor
{
	class AddGameObjectShapeCommand : public Command
	{
	private:
		std::weak_ptr<Scene> m_scene;
		std::weak_ptr<GameObject> m_object;
		std::weak_ptr<EEObject> m_previousSelection;

		PrimitiveType m_shape;

		static const char* GetShapeName(PrimitiveType shape)
		{
			switch (shape)
			{
			case PrimitiveType::Cube:
				return "Cube";
			case PrimitiveType::Plane:
				return "Plane";
			case PrimitiveType::Quad:
				return "Quad";
			case PrimitiveType::UVSphere:
				return "UV Sphere";
			case PrimitiveType::Capsule:
				return "Capsule";
			default:
				return "GameObject";
			}
		}

	public:
		AddGameObjectShapeCommand(std::weak_ptr<Scene> scene, PrimitiveType shape) : m_scene(std::move(scene)), m_shape(shape)
		{
		}

		void Execute() override
		{
			auto scene = m_scene.lock();
			if (!scene)
				return;

			auto object = GameObject::Create(GetShapeName(m_shape), scene);

			object->AddComponent<Model>(m_shape);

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

			if (auto object = m_object.lock())
			{
				object->Destroy();
			}
		}
	};
}
