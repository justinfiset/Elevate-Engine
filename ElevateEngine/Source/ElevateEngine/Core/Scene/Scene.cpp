module;

#include <format>
#include <type_traits>
#include <cstdint>
#include <string>
#include <vector>
#include <algorithm>
#include <memory>
#include <ranges>

module Elevate.Core.Scene;

// Foundations
import Elevate.Foundations.Assert;
import Elevate.Foundations.CoreLogger;
// Core
// Import only the game-context module: importing Elevate.Core.Application here
// makes Core.Scene depend on Application, which closes a module cycle through
// PhysicsSystem and Rigidbody.
import Elevate.Core.Application.GameContext;
import Elevate.Core.Events;
import Elevate.Core.Objects.ObjectPtr;

namespace Elevate
{
	std::uint32_t Scene::s_nextRegistryId = 1;

	std::string Component::GetPersistenceData() const
	{
		return {};
	}

	void Component::SetPersistenceData(const std::string&)
	{
	}

	void Component::Reinitialize()
	{
		Destroy();
		Init();
	}

	Scene::Scene() : Scene(nullptr, "DefaultScene", SceneType::RuntimeScene)
	{
	}

	Scene::Scene(SceneManager* sceneManager, std::string name, SceneType type) : m_name(name), m_type(type)
	{
		Assert::That(sceneManager != nullptr, "Scene Manager is null.");
		m_sceneManager = sceneManager;

		m_registryId = s_nextRegistryId;
		s_nextRegistryId++;
		m_sceneManager->GetComponentRegistry().CreateRegistry(m_registryId);

		CoreLogger::Trace("Created scene '{}' with registry id: {}", m_name.c_str(), m_registryId);
	}

	Scene::~Scene()
	{
	}

	void Scene::OnAwake()
	{
		for (const auto& obj : m_rootObjects)
		{
			obj->Awake();
		}
	}

	void Scene::OnStart()
	{
		for (const auto& obj : m_rootObjects)
		{
			obj->Start();
		}
	}

	std::string Scene::GetName() const
	{
		return m_name;
	}

	void Scene::UpdateScene()
	{
		const GameContextState gameState = GetGameState();
		switch (m_type)
		{
		case SceneType::EditorScene:
			if (gameState != GameContextState::EditorMode)
			{
				return;
			}
			break;
		case SceneType::RuntimeScene:
			if (gameState != GameContextState::Runtime)
			{
				return;
			}
			break;
		case SceneType::DebugScene:
			break;
		}

		for (const auto& obj : m_rootObjects)
		{
			obj->Update();
		}
	}

	void Scene::RenderScene()
	{
		for (EEObjectPtr<GameObject> obj : m_rootObjects)
		{
			switch (m_type)
			{
			case SceneType::EditorScene:
				if (GetGameState() == EditorMode)
				{
					obj->Render();
				}

				break;
			case SceneType::RuntimeScene:
				obj->Render();

				if (GetGameState() == EditorMode)
				{
					obj->RenderInEditor();
				}

				break;
			case SceneType::DebugScene:
				obj->Render();
				break;
			}
		}
	}

	void Scene::Notify(Event& e)
	{
		for (EEObjectPtr<GameObject> obj : m_rootObjects)
		{
			obj->Notify(e);
		}
	}

	void Scene::AddObject(const EEObjectPtr<GameObject>& newObject, const std::weak_ptr<GameObject>& parent)
	{
		if (!newObject)
			return;

		if (!parent.lock())
		{
			AddRootObject(newObject);
		}
		else
		{
			if (newObject->GetScene() == parent.lock()->GetScene())
			{
				newObject->SetParent(parent);
			}
			else
			{
				CoreLogger::Error("Cannot add a child object from a different scene.");
			}
		}
	}

	ComponentRegistry& Scene::GetComponentRegistry()
	{
		Assert::That(m_sceneManager != nullptr, "SceneManager is null.");
		return m_sceneManager->GetComponentRegistry();
	}

	uint32_t Scene::GetRegistryId()
	{
		return m_registryId;
	}

	void Scene::RemoveFromRoot(const EEObjectPtr<GameObject>& object)
	{
		auto it = std::find(m_rootObjects.begin(), m_rootObjects.end(), object);
		if (it != m_rootObjects.end())
		{
			m_rootObjects.erase(it);
		}
	}

	void Scene::AddRootObject(const EEObjectPtr<GameObject>& newRootObject)
	{
		if (!newRootObject)
		{
			return;
		}

		if (std::ranges::find(m_rootObjects, newRootObject) != m_rootObjects.end())
		{
			return;
		}

		newRootObject->m_parent.reset();
		newRootObject->m_scene = this;
		m_rootObjects.push_back(newRootObject);
	}
}
