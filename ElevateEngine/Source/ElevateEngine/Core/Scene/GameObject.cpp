module;

#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <glm/gtx/matrix_decompose.hpp> // iwyu: keep

module Elevate.Core.Scene;

import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Assert;
import Elevate.Foundations.Guid;

import Elevate.Audio.SoundEngine;

import Elevate.Core.Types.TypeLayout;
import Elevate.Core.Types.TypeField;
import Elevate.Core.Types.TypeRegistry;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Events.Event;

namespace Elevate
{
	uint32_t GameObject::s_goIdCount = 0;

	GameObject::GameObject(std::string name, std::shared_ptr<Scene> scene, std::shared_ptr<GameObject> parent)
		: m_name(name), m_scene(scene.get()), m_parent(parent)
	{
		m_goId = s_goIdCount;
		s_goIdCount++;
		CoreLogger::Trace("Created object '{}', id='{}', GUID='{}'", m_name, m_goId, m_guid.ToString());
	}

	void GameObject::SetFromGlobalMatrix(const glm::mat4& newWorld)
	{
		glm::mat4 newLocal = newWorld;

		if (const auto parent = m_parent.lock())
		{
			newLocal = glm::inverse(parent->GenGlobalMatrix()) * newWorld;
		}

		glm::vec3 scale;
		glm::quat rotationQuat;
		glm::vec3 position;
		glm::vec3 skew;
		glm::vec4 perspective;

		if (!glm::decompose(newLocal, scale, rotationQuat, position, skew, perspective))
		{
			return;
		}

		rotationQuat = glm::normalize(rotationQuat);

		SetPosition(position);
		m_Transform.SetRotationQuat(rotationQuat);
		SetScale(scale);
	}

	glm::vec3 GameObject::GetGlobalPosition()
	{
		glm::mat4 global = GenGlobalMatrix();
		return glm::vec3(global[3]);
	}

	void GameObject::Awake()
	{
		for (Component* comp : GetComponents())
		{
			if (comp->IsActive())
			{
				comp->Awake();
			}
		}

		for (const auto& child : m_childs)
		{
			child->Awake();
		}
	}

	void GameObject::Start()
	{
		for (Component* comp : GetComponents())
		{
			if (comp->IsActive())
			{
				comp->Start();
			}
		}

		for (const auto& child : m_childs)
		{
			child->Start();
		}
	}

	void GameObject::Update()
	{
		// TODO MAKE GETCOMPONENTS ONLY RETURN ACTIVE COMOPNENTS TO PREVENT THE CHECK
		for (Component* comp : GetComponents())
		{
			if (comp->IsActive())
			{
				comp->Update();
			}
		}

		const auto children = m_childs;
		for (const auto& child : children)
		{
			if (child)
			{
				child->Update();
			}
		}
	}

	void GameObject::Render()
	{
		// TODO MAKE GETCOMPONENTS ONLY RETURN ACTIVE COMOPNENTS TO PREVENT THE CHECK
		for (Component* comp : GetComponents())
		{
			if (comp->IsActive())
			{
				comp->Render();
			}
		}

		const auto children = m_childs;
		for (const auto& child : children)
		{
			if (child)
			{
				child->Render();
			}
		}
	}

	void GameObject::Notify(Event& e)
	{
		for (Component* comp : GetComponents())
		{
			if (comp->IsActive())
			{
				comp->OnNotify(e);
			}
		}

		const auto children = m_childs;
		for (const auto& child : children)
		{
			if (child)
			{
				child->Notify(e);
			}
		}
	}

	void GameObject::OnSetPosition()
	{
		if (m_entityId != INVALID_ENTITY_ID && m_isInitialized)
		{
			SoundEngine::UpdatePosition(this);
		}

		for (Component* comp : GetComponents())
		{
			if (comp->IsActive())
			{
				comp->OnSetPosition();
			}
		}

		for (const auto& child : m_childs)
		{
			child->OnSetPosition();
		}
	}

	void GameObject::OnSetRotation()
	{
		for (Component* comp : GetComponents())
		{
			if (comp->IsActive())
			{
				comp->OnSetRotation();
			}
		}

		for (const auto& child : m_childs)
		{
			child->OnSetRotation();
		}
	}

	void GameObject::OnSetScale()
	{
		for (Component* comp : GetComponents())
		{
			if (comp->IsActive())
			{
				comp->OnSetScale();
			}
		}

		for (const auto& child : m_childs)
		{
			child->OnSetScale();
		}
	}

	std::string GameObject::GetName() const
	{
		return m_name;
	}

	TypeLayout GameObject::GetLayout() const
	{
		std::vector<TypeField> allFields;

		// Add the guid
		allFields.push_back(::Elevate::TypeField("m_guid", EngineDataType::GUID, GetGuidOffset()));

		for (const ::Elevate::TypeField& field : generated_classEntry.ClassFieldStack)
		{
			allFields.push_back(field);
		}

		// Add all the components
		for (const auto& component : GetComponents())
		{
			const auto& layout = component->GetLayout();
			TypeField field;
			field.children.insert(std::end(field.children), layout.begin(), layout.end());
			field.name = layout.GetName();
			field.type = EngineDataType::Custom;

			allFields.push_back(field);
		}

		return TypeLayout(this, GetName(), allFields);
	}

	void GameObject::Initialize()
	{
		if (!m_scene)
		{
			CoreLogger::Error("Object {} must be linked with an existing scene!", m_name);
			return;
		}

		if (m_parent.lock())
		{
			m_parent.lock()->AddChild(GetShared());
		}
		else
		{
			m_scene->AddRootObject(GetShared());
		}

		m_entityId = Registry().CreateEntity(m_scene->GetRegistryId());
		Assert::That(m_entityId != INVALID_ENTITY_ID, "Could not create a valid entity for GameObject : {}", m_name);

		SoundEngine::RegisterGameObject(this);
		m_isInitialized = true;
	}

	ComponentRegistry& GameObject::Registry() const
	{
		return m_scene->GetComponentRegistry();
	}

	uint32_t GameObject::RegistryId() const
	{
		return m_scene->GetRegistryId();
	}

	GameObject::~GameObject()
	{
		SoundEngine::UnregisterGameObject(this);

		if (m_scene && m_entityId != INVALID_ENTITY_ID)
		{
			Registry().DestroyEntity(m_scene->GetRegistryId(), m_entityId);
		}
	}

	std::shared_ptr<GameObject> GameObject::GetShared()
	{
		return std::static_pointer_cast<GameObject>(shared_from_this());
	}

	std::weak_ptr<GameObject> GameObject::GetWeak()
	{
		return std::static_pointer_cast<GameObject>(shared_from_this());
	}

	std::shared_ptr<const GameObject> GameObject::GetShared() const
	{
		return std::static_pointer_cast<const GameObject>(shared_from_this());
	}

	std::weak_ptr<const GameObject> GameObject::GetWeak() const
	{
		return std::static_pointer_cast<const GameObject>(shared_from_this());
	}

	std::vector<Component*> GameObject::GetComponents()
	{
		std::vector<Component*> components;
		components.reserve(m_componentTraits.size());

		for (ComponentTypeTrait* trait : m_componentTraits)
		{
			if (trait && trait->getter)
			{
				if (Component* component = static_cast<Component*>(trait->getter(this)))
				{
					components.push_back(component);
				}
			}
		}

		return components;
	}

	std::vector<const Component*> GameObject::GetComponents() const
	{
		std::vector<const Component*> components;
		components.reserve(m_componentTraits.size());

		for (ComponentTypeTrait* trait : m_componentTraits)
		{
			if (trait && trait->const_getter)
			{
				if (const Component* component = static_cast<const Component*>(trait->const_getter(this)))
				{
					components.push_back(component);
				}
			}
		}

		return components;
	}

	void GameObject::RenderInEditor()
	{
		for (Component* comp : GetComponents())
		{
			comp->RenderInEditor();
		}

		for (const auto& child : m_childs)
		{
			child->RenderInEditor();
		}
	}

	void GameObject::RenderWhenSelected()
	{
		// TODO MAKE GETCOMPONENTS ONLY RETURN ACTIVE COMOPNENTS TO PREVENT THE CHECK
		for (Component* comp : GetComponents())
		{
			if (comp->IsActive())
			{
				comp->RenderWhenSelected();
			}
		}

		for (const auto& child : m_childs)
		{
			child->RenderWhenSelected();
		}
	}

	void GameObject::SetParent(const std::weak_ptr<GameObject>& newParent, ReparentMode mode)
	{
		// Keep this object alive throughout reparenting.
		std::shared_ptr<GameObject> self = GetShared();

		std::shared_ptr<GameObject> parent = newParent.lock();
		std::shared_ptr<GameObject> oldParent = m_parent.lock();

		if (parent == oldParent)
		{
			return;
		}

		// Prevent circular parenting.
		for (auto ancestor = parent; ancestor; ancestor = ancestor->m_parent.lock())
		{
			if (ancestor.get() == this)
			{
				CoreLogger::Warn("Cannot parent '{}' to itself or one of its descendants.", m_name);
				return;
			}
		}

		// Prevent parenting across different scenes.
		if (parent && parent->m_scene != m_scene)
		{
			CoreLogger::Warn("Cannot parent objects from different scenes.");
			return;
		}

		glm::mat4 globalMatrix(1.0f);

		if (mode == ReparentMode::KeepWorldTransform)
		{
			globalMatrix = GenGlobalMatrix();

			// Make sure the new parent's transform can be inverted.
			if (parent)
			{
				const float determinant = glm::determinant(parent->GenGlobalMatrix());

				if (!std::isfinite(determinant) || std::abs(determinant) < 1e-8f)
				{
					CoreLogger::Warn("Cannot parent '{}' to an object with a singular transform.", m_name);
					return;
				}
			}
		}

		// Detach from the previous parent or scene root.
		if (oldParent)
		{
			oldParent->RemoveChild(self);
		}
		else if (m_scene)
		{
			m_scene->RemoveFromRoot(self);
		}

		// Update hierarchy.
		m_parent = parent;

		if (parent)
		{
			parent->AddChild(self);
		}
		else if (m_scene)
		{
			m_scene->AddRootObject(self);
		}

		// Restore the complete world transform.
		if (mode == ReparentMode::KeepWorldTransform)
		{
			SetFromGlobalMatrix(globalMatrix);
		}
	}

	void GameObject::Destroy()
	{
		std::shared_ptr<GameObject> keepAlive = GetShared();

		if (const std::shared_ptr<GameObject> parent = m_parent.lock())
		{
			parent->RemoveChild(keepAlive);
		}
		else if (m_scene)
		{
			m_scene->RemoveFromRoot(keepAlive);
		}

		auto childsCopy = m_childs;
		for (const auto& child : childsCopy)
		{
			if (child)
			{
				child->Destroy();
			}
		}
		m_childs.clear();
		m_parent.reset();
	}

	void GameObject::AddChild(const EEObjectPtr<GameObject>& child)
	{
		if (child)
		{
			child->m_parent = GetShared();
			m_childs.emplace(child);
			m_scene->RemoveFromRoot(child);
		}
	}

	void GameObject::RemoveChild(const EEObjectPtr<GameObject>& child)
	{
		m_childs.erase(child);
	}

	std::shared_ptr<GameObject> GameObject::Create(std::string name, std::shared_ptr<Scene> scene, std::shared_ptr<GameObject> parent)
	{
		std::shared_ptr<GameObject> obj = std::make_shared<GameObject>(name, scene, parent);
		obj->Initialize();
		obj->SetPosition({0.0f, 0.0f, 0.0f});
		return obj;
	}

	glm::mat4 GameObject::GenGlobalMatrix() const
	{
		if (auto parent = m_parent.lock())
		{
			return parent->GenGlobalMatrix() * GetModelMatrix();
		}

		return GetModelMatrix();
	}
}
