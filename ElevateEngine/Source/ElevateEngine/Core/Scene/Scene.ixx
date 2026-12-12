module;

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <ElevateEngine/Core/Reflection/Reflection.h>
export module Elevate.Core.Scene:Scene;

import Elevate.Core.Events.Event;
import Elevate.Core.Objects.Object;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Foundations.Guid;

import :Fwd;
import :ComponentRegistry;
import :SceneType;

export namespace Elevate
{
	class Scene : public EEObject
	{
		BEGIN_OBJECT(Scene);
		using Super = EEObject;

	public:
		Scene();
		Scene(SceneManager* sceneManager, std::string name, SceneType type = SceneType::RuntimeScene);
		virtual ~Scene();

		virtual void Init() {
			// To implement in custom scene declaration if needed
		};

		virtual void OnAwake();
		virtual void OnStart();
		virtual void UpdateScene();
		virtual void RenderScene();
		virtual void Notify(Event& event); // Dispatch an event to gameobjects
		std::string GetName() const override;
		void SetName(const std::string& name) override
		{
			m_name = name;
		}

		void AddObject(const EEObjectPtr<GameObject>& newObject, const std::weak_ptr<GameObject>& parent);
		std::shared_ptr<GameObject> FindObjectByGuid(const Guid& guid) const;
		const std::vector<EEObjectPtr<GameObject>>& GetRootObjects() const
		{
			return m_rootObjects;
		}

		static const std::vector<Scene*>& GetAliveScenes();

		inline SceneType GetType() const
		{
			return m_type;
		}

		const std::string& GetSkyboxPath() const
		{
			return m_skyboxPath;
		}

		void SetSkyboxPath(const std::string& skyboxPath)
		{
			m_skyboxPath = skyboxPath;
		}

		uint32_t GetRegistryId();
		ComponentRegistry& GetComponentRegistry();

		template <typename T, typename... Args>
		T& EmplaceContext(Args&&... args)
		{
			return GetComponentRegistry().EmplaceContext<T>(m_registryId, std::forward<Args>(args)...);
		}

		template <typename T>
		T* TryGetContext()
		{
			return GetComponentRegistry().TryGetContext<T>(m_registryId);
		}

		template <typename T>
		bool HasContext()
		{
			return GetComponentRegistry().HasContext<T>(m_registryId);
		}

		void RemoveFromRoot(const EEObjectPtr<GameObject>& object);
		void AddRootObject(const EEObjectPtr<GameObject>& newRootObject);

	private:
		static uint32_t s_nextRegistryId;
		SceneManager* m_sceneManager = nullptr;

		std::string m_name;
		PROPERTY(m_name);

		SceneType m_type;
		PROPERTY(m_type);

		std::string m_skyboxPath;
		PROPERTY(m_skyboxPath);

		// Component registry id for all entt::entity
		uint32_t m_registryId;

		// Root objects of the scene hierarchy.
		std::vector<EEObjectPtr<GameObject>> m_rootObjects;
		PROPERTY(m_rootObjects);

		END_OBJECT_CUSTOM();
		DECLARE_AUTO_OBJECT_LAYOUT();
	};
}