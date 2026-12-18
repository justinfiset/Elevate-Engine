module;

#include <cmath>
#include <memory>
#include <utility>

#include <glm/geometric.hpp>	  // iwyu: keep
#include <glm/gtc/quaternion.hpp> // iwyu: keep
#include <glm/vec3.hpp>			  // iwyu: keep

export module Elevate.Editor.Commands.GameobjectCommand;

// Core
import Elevate.Core.Scene;
import Elevate.Core.Objects;
// Editor
import Elevate.Editor.Selection;
import Elevate.Editor.Commands.Command;

export namespace Elevate::Editor
{
	struct TransformSnapshot
	{
		glm::vec3 position{0.0f};
		glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
		glm::vec3 scale{1.0f};

		static TransformSnapshot Capture(const GameObject& object)
		{
			const auto& transform = object.GetTransform();
			return {transform.GetPosition(), transform.GetRotationQuat(), transform.GetScale()};
		}

		bool IsCloseTo(const TransformSnapshot& other) const
		{
			const glm::vec3 positionDelta = position - other.position;
			const glm::vec3 scaleDelta = scale - other.scale;
			return glm::dot(positionDelta, positionDelta) < 1e-10f && glm::dot(scaleDelta, scaleDelta) < 1e-10f &&
				   std::abs(glm::dot(rotation, other.rotation)) > 1.0f - 1e-6f;
		}
	};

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

	class SetTransformCommand : public Command
	{
	public:
		SetTransformCommand(std::weak_ptr<GameObject> object, const TransformSnapshot& before, const TransformSnapshot& after)
			: m_object(std::move(object)), m_before(before), m_after(after)
		{
		}

		void Execute() override
		{
			Apply(m_after);
		}

		void Undo() override
		{
			Apply(m_before);
		}

	private:
		void Apply(const TransformSnapshot& snapshot)
		{
			if (auto object = m_object.lock())
			{
				object->SetPosition(snapshot.position);
				object->SetRotationQuat(snapshot.rotation);
				object->SetScale(snapshot.scale);
			}
		}

		std::weak_ptr<GameObject> m_object;
		TransformSnapshot m_before;
		TransformSnapshot m_after;
	};
}