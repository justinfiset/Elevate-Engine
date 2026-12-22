module;

#include <algorithm>
#include <vector>
#include <set>
#include <memory>
#include <string>
#include <cstdint>
#include <type_traits>
#include <utility>

#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <ElevateEngine/Core/Reflection/Reflection.h>

export module Elevate.Core.Scene:GameObject;

import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Assert;

import Elevate.Core.Events.Event;
import Elevate.Core.Objects.Object;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Objects.Category;

import Elevate.Core.Transform.ITransformable;
import Elevate.Core.Types.TypeRegistry;

import Elevate.Audio.Object;

import :Fwd;
import :Component;
import :ComponentRegistry;

export namespace Elevate
{
	constexpr uint32_t INVALID_ENTITY_ID = ComponentRegistry::InvalidEntity;

	enum class ReparentMode
	{
		KeepLocalTransform,
		KeepWorldTransform
	};

	class GameObject : public ITransformable, public EEObject, public IAudioObject
	{
	public:
		BEGIN_OBJECT(GameObject);
		using Super = EEObject;

		GameObject(std::string name, std::shared_ptr<Scene> scene, std::shared_ptr<GameObject> parent = nullptr);

		~GameObject();

		std::shared_ptr<GameObject> GetShared();
		std::weak_ptr<GameObject> GetWeak();
		std::shared_ptr<const GameObject> GetShared() const;
		std::weak_ptr<const GameObject> GetWeak() const;

		std::vector<Component*> GetComponents();
		std::vector<const Component*> GetComponents() const;

		void SetName(const std::string& name) override
		{
			m_name = name;
		}

		std::string GetName() const override;
		TypeLayout GetLayout() const override;

		void SetParent(const std::weak_ptr<GameObject>& parent, ReparentMode mode = ReparentMode::KeepWorldTransform);
		std::shared_ptr<GameObject> GetParent() const
		{
			return m_parent.lock();
		}
		void Destroy();
		void RemoveChild(const EEObjectPtr<GameObject>& child);

		inline uint32_t GetEntityId()
		{
			return m_entityId;
		}
		inline uint32_t GetObjectId() override
		{
			return m_goId;
		}

		glm::vec3& GetPosition() override
		{
			return ITransformable::GetPosition();
		}
		glm::vec3 GetUp() const override
		{
			return GetTransform().GetUp();
		}
		glm::vec3 GetForward() const override
		{
			return GetTransform().GetForward();
		}

		inline const bool HasChild() const
		{
			return !m_childs.empty();
		}
		inline std::set<EEObjectPtr<GameObject>> GetChilds() const
		{
			return m_childs;
		}

		static std::shared_ptr<GameObject> Create(std::string name, std::shared_ptr<Scene> scene, std::shared_ptr<GameObject> parent = nullptr);

		Scene* GetScene()
		{
			return m_scene;
		}

		glm::mat4 GenGlobalMatrix() const;
		void SetFromGlobalMatrix(const glm::mat4& newWorld);
		glm::vec3 GetGlobalPosition();

		// Component operations: definitions in GameObjectImpl

		template <typename T, typename... Args>
		T& AddComponent(Args&&... args);

		template <typename T>
		T* GetComponent(bool onlyReturnActive = false);

		template <typename T>
		const T* GetComponent(bool onlyReturnActive = false) const;

		template <typename T>
		bool HasComponent();

		template <typename T>
		void RemoveComponent();

	protected:
		void Awake();
		void Start();
		void Update();
		void Render();
		void Notify(Event& event);

		// ITransformable
		void OnSetPosition() override;
		void OnSetRotation() override;
		void OnSetScale() override;

		// Editor Rendering
		void RenderInEditor();

	public:
		void RenderWhenSelected();

	protected:
		// Parent management
		void AddChild(const EEObjectPtr<GameObject>& child);

	private:
		void Initialize();

		ComponentRegistry& Registry() const;
		uint32_t RegistryId() const;

	private:
		std::string m_name;
		PROPERTY(m_name);

		std::weak_ptr<GameObject> m_parent;
		std::set<EEObjectPtr<GameObject>> m_childs;

		uint32_t m_entityId = INVALID_ENTITY_ID;
		uint32_t m_goId = INVALID_ENTITY_ID;

		// Only the component traits actually present on this object. Iterating
		// TypeRegistry::GetEntries() for every Update/Render/Notify call made
		// input events extremely expensive while rotating the camera.
		std::vector<ComponentTypeTrait*> m_componentTraits;

		static uint32_t s_goIdCount;
		bool m_isInitialized = false;

		Scene* m_scene;

		END_OBJECT_CUSTOM();

		friend class Scene;
		friend class TypeRegistry;
	};
}

namespace Elevate
{
	template <typename T, typename... Args>
	T& GameObject::AddComponent(Args&&... args)
	{
		static_assert(std::is_base_of_v<Component, T>, "AddComponent: T must derive from Component.");

		auto& registry = Registry();
		const uint32_t registryId = RegistryId();

		if (T* existing = registry.TryGet<T>(registryId, m_entityId))
		{
			CoreLogger::Error("Error: Tried to add an already existing component to the {} GameObject", m_name);
			return *existing;
		}

		T& comp = registry.Add<T>(registryId, m_entityId, std::forward<Args>(args)...);
		comp.gameObject = this;

		ComponentTypeTrait* trait = TypeRegistry::GetEntry<T>().template GetTrait<ComponentTypeTrait>();
		if (trait && std::find(m_componentTraits.begin(), m_componentTraits.end(), trait) == m_componentTraits.end())
		{
			m_componentTraits.push_back(trait);
		}

		comp.Init();
		return comp;
	}

	template <typename T>
	T* GameObject::GetComponent(bool onlyReturnActive)
	{
		static_assert(std::is_base_of_v<Component, T>, "GetComponent: T must derive from Component.");

		T* component = Registry().TryGet<T>(RegistryId(), m_entityId);
		if (onlyReturnActive && component && !component->IsActive())
			return nullptr;
		return component;
	}

	template <typename T>
	const T* GameObject::GetComponent(bool onlyReturnActive) const
	{
		static_assert(std::is_base_of_v<Component, T>, "GetComponent: T must derive from Component.");

		const T* component = Registry().TryGet<T>(RegistryId(), m_entityId);
		if (onlyReturnActive && component && !component->IsActive())
			return nullptr;
		return component;
	}

	template <typename T>
	bool GameObject::HasComponent()
	{
		static_assert(std::is_base_of_v<Component, T>, "HasComponent: T must derive from Component.");
		return Registry().Has<T>(RegistryId(), m_entityId);
	}

	template <typename T>
	void GameObject::RemoveComponent()
	{
		static_assert(std::is_base_of_v<Component, T>, "RemoveComponent: T must derive from Component.");

		auto& registry = Registry();
		const uint32_t registryId = RegistryId();

		T* component = registry.TryGet<T>(registryId, m_entityId);
		if (!component)
		{
			CoreLogger::Error("Trying to remove a missing component. You need to add the component before removing it.");
			return;
		}

		component->Destroy();
		registry.Remove<T>(registryId, m_entityId);

		if (ComponentTypeTrait* trait = TypeRegistry::GetEntry<T>().template GetTrait<ComponentTypeTrait>())
		{
			m_componentTraits.erase(std::remove(m_componentTraits.begin(), m_componentTraits.end(), trait), m_componentTraits.end());
		}
	}
}
