module;

#include <functional>
#include <memory>
#include <string>
#include <typeindex>

export module Elevate.Core.Scene:Component;

import Elevate.Core.Events.Event;
import Elevate.Core.Objects.Object;
import Elevate.Core.Types.TypeRegistry;

import Elevate.Renderer.Texture;

import :Fwd;
export import :ComponentTypeTrait;

export namespace Elevate
{
	template <>
	inline constexpr bool reflection_stop_v<Component> = true;

	class Component : public EEObject
	{
		friend class GameObject;
		friend class Scene;

	public:
		using Super = Component;

		std::function<bool()> RemoveFromGOFunc;

		Component();
		virtual ~Component() = default;

		// Reflection methods
		virtual Component* Clone() = 0;
		virtual void CopyFrom(Component* other) = 0;
		virtual GameObjectComponentFactory GetFactory() const = 0;
		virtual GameObjectComponentDestructor GetDestructor() const = 0;

#ifdef EE_EDITOR_BUILD
		virtual std::shared_ptr<Texture> GetEditorIcon() const
		{
			return nullptr;
		}
		virtual const void* GetEditorIconHandle() const
		{
			return nullptr;
		}
#endif

		void SetActive(bool newState)
		{
			m_IsActive = newState;
		}
		bool IsActive() const
		{
			return m_IsActive;
		}

		// EEObject Implementation
		// If no overrode, an empty layout is generated and nothing is shown in the inspector
		virtual std::string GetName() const
		{
			return "Unknown Component";
		}
		virtual std::type_index GetTypeIndex() const
		{
			return typeid(Component);
		}

		virtual bool RemoveFromGameObject()
		{
			return false;
		}

		// Optional non-reflected data needed to rebuild component-owned runtime
		// state (for example generated meshes) after a scene is loaded.
		virtual std::string GetPersistenceData() const;
		virtual void SetPersistenceData(const std::string& data);

		// Components register with engine systems in Init(). Re-run Destroy()
		// and Init() after deserialization so those systems see saved values.
		void Reinitialize();

	protected:
		virtual void Init()
		{
		}
		virtual void Destroy()
		{
		}
		virtual void Update()
		{
		}

		virtual void Awake()
		{
		}
		virtual void Start()
		{
		}

		virtual void Render()
		{
		}
		virtual void RenderInEditor()
		{
		} // Function that is only called if we are in the editor
		virtual void RenderWhenSelected()
		{
		}

		// Transform callbacks
		virtual void OnSetPosition()
		{
		}
		virtual void OnSetRotation()
		{
		}
		virtual void OnSetScale()
		{
		}

		virtual void OnNotify(Event& event)
		{
		}

	public:
		GameObject* gameObject = nullptr;

	protected:
		bool m_IsActive = true;
	};
}