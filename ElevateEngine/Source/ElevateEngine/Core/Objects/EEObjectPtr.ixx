module;

#include <memory>
#include <type_traits>

export module Elevate.Core.Objects.ObjectPtr;

import Elevate.Foundations.Bytes;
import Elevate.Foundations.Guid;
import Elevate.Serialization.ISerializable;
import Elevate.Core.Objects.Object;

export namespace Elevate
{
	namespace Detail
	{
		std::shared_ptr<EEObject> ResolveSceneObjectHelper(const Guid& guid);
	}
	// Only enable the assertion if the type is defined, otherwise, we will get an imcomplete type error
#ifdef EE_ASSERTS_ENABLED
	namespace Internal
	{
		template <typename T, typename = void>
		struct is_valid_ee_object : std::true_type
		{
		};

		template <typename T>
		struct is_valid_ee_object<T, std::void_t<decltype(sizeof(T))>> : std::bool_constant<std::is_base_of_v<EEObject, T>>
		{
		};

		template <typename T>
		inline constexpr bool is_valid_ee_object_v = is_valid_ee_object<T>::value;
	}

#define VALIDATE_OBJECTPTR_TYPE(T) static_assert(Internal::is_valid_ee_object_v<T>, "T must derive from EEObject")

#else

#define VALIDATE_OBJECTPTR_TYPE(T)

#endif

	namespace Detail
	{
		std::shared_ptr<EEObject> ResolveAssetHelper(const Guid& guid);

		using ObjectResolverFn = std::shared_ptr<EEObject> (*)(const Guid&);
		void RegisterObjectResolver(ObjectResolverFn resolver);
	}

	class IEEObjectPtr : public ISerializable
	{
	public:
		~IEEObjectPtr() override = default;

		virtual const Guid& GetGuid() const = 0;
		virtual void SetGuid(const Guid& guid) = 0;
		virtual void SetObject(const std::shared_ptr<EEObject>& object) = 0;
		virtual void ResetObject() = 0;
	};

	template <typename T>
	class EEObjectPtr : public IEEObjectPtr
	{
	private:
		// Allow other type to interact with other's private members
		template <typename U>
		friend class EEObjectPtr;

		mutable std::shared_ptr<T> m_ptr = nullptr;
		mutable std::shared_ptr<EEObject> m_baseOwner = nullptr;
		mutable Guid m_guid{};

	private:
		void UpdateGuid() const
		{
			if (m_ptr)
			{
				m_guid = m_ptr->GetGuid();
			}
			else if (m_baseOwner)
			{
				m_guid = m_baseOwner->GetGuid();
			}
			// else: keep existing GUID (may be an unresolved scene/asset reference).
		}

	public:
		EEObjectPtr() : m_ptr(nullptr), m_baseOwner(nullptr), m_guid(Guid{})
		{
			VALIDATE_OBJECTPTR_TYPE(T);
		}
		EEObjectPtr(std::nullptr_t) noexcept : m_ptr(nullptr), m_baseOwner(nullptr), m_guid(Guid{})
		{
		}
		EEObjectPtr(std::shared_ptr<T> ptr) : m_ptr(std::move(ptr)), m_baseOwner(nullptr)
		{
			VALIDATE_OBJECTPTR_TYPE(T);
			UpdateGuid();
		}
		EEObjectPtr(const EEObjectPtr<T>& other) : m_ptr(other.m_ptr), m_baseOwner(other.m_baseOwner), m_guid(other.m_guid)
		{
		}

		explicit EEObjectPtr(const Guid& guid) : m_ptr(nullptr), m_baseOwner(nullptr), m_guid(guid)
		{
			VALIDATE_OBJECTPTR_TYPE(T);
		}

		void SetGuid(const Guid& guid) override
		{
			if (m_guid != guid)
			{
				m_guid = guid;
				m_ptr = nullptr;
				m_baseOwner = nullptr;
			}
		}

		void SetObject(const std::shared_ptr<EEObject>& object) override
		{
			// Store as base first; cast on get() so this virtual method does not
			// require T to be complete at template instantiation sites.
			m_baseOwner = object;
			m_ptr = nullptr;
			if (object)
			{
				m_guid = object->GetGuid();
			}
			// If null is passed (e.g. unresolved scene fixup), keep existing GUID
			// so the reference can be resolved later.
		}

		const Guid& GetGuid() const override
		{
			return m_guid;
		}

		void ResetObject() override
		{
			reset();
		}

		ByteBuffer Serialize() const override;
		// todo : virtual void Deserialize(const ByteBuffer& data);

		T* get() const
		{
			if (m_ptr)
			{
				return m_ptr.get();
			}

			if (m_baseOwner)
			{
				m_ptr = std::static_pointer_cast<T>(m_baseOwner);
				return m_ptr.get();
			}

			if (m_guid.IsValid())
			{
				// Assets are resolved via the asset registry; scene objects via the
				// registered scene resolver (fallback when fixup hasn't rebound yet).
				auto resolved = Detail::ResolveSceneObjectHelper(m_guid);
				if (resolved)
				{
					m_baseOwner = resolved;
					m_ptr = std::static_pointer_cast<T>(m_baseOwner);
					return m_ptr.get();
				}
				// Keep GUID intact when unresolved (scene load/fixup order, missing target).
			}
			return nullptr;
		}

		T* operator->() const noexcept
		{
			return get();
		}

		T& operator*() const noexcept
		{
			return *get();
		}

		explicit operator bool() const noexcept
		{
			return get() != nullptr;
		}

		bool operator==(const EEObjectPtr<T>& other) const noexcept
		{
			return m_guid == other.m_guid;
		}

		bool operator==(const std::shared_ptr<T>& other) const noexcept
		{
			VALIDATE_OBJECTPTR_TYPE(T);

			if (!other)
			{
				return !m_guid.IsValid();
			}
			return m_guid == other->GetGuid();
		}

		template <typename U, typename = std::enable_if_t<std::is_base_of_v<T, U>>>
		EEObjectPtr(const EEObjectPtr<U>& other) : m_ptr(std::static_pointer_cast<T>(other.m_ptr)), m_baseOwner(other.m_baseOwner), m_guid(other.m_guid)
		{
			VALIDATE_OBJECTPTR_TYPE(T);
		}

		template <typename U, typename = std::enable_if_t<std::is_base_of_v<T, U>>>
		EEObjectPtr<T>& operator=(const EEObjectPtr<U>& other)
		{
			if ((void*)this != (void*)&other)
			{
				m_ptr = std::static_pointer_cast<T>(other.m_ptr);
				m_baseOwner = other.m_baseOwner;
				m_guid = other.m_guid;
			}
			return *this;
		}

		EEObjectPtr<T>& operator=(const EEObjectPtr<T>& other)
		{
			if (this != &other)
			{
				m_ptr = other.m_ptr;
				m_baseOwner = other.m_baseOwner;
				m_guid = other.m_guid;
			}
			return *this;
		}

		EEObjectPtr<T>& operator=(std::shared_ptr<T> ptr)
		{
			VALIDATE_OBJECTPTR_TYPE(T);
			m_ptr = std::move(ptr);
			m_baseOwner = nullptr;
			UpdateGuid();
			return *this;
		}

		EEObjectPtr<T>& operator=(std::nullptr_t) noexcept
		{
			m_ptr.reset();
			m_baseOwner.reset();
			UpdateGuid();
			return *this;
		}

		void reset(std::shared_ptr<T> ptr)
		{
			VALIDATE_OBJECTPTR_TYPE(T);
			m_ptr = std::move(ptr);
			m_baseOwner = nullptr;
			UpdateGuid();
		}

		void reset(T* rawPtr)
		{
			VALIDATE_OBJECTPTR_TYPE(T);
			if (rawPtr)
			{
				m_ptr = std::static_pointer_cast<T>(rawPtr->shared_from_this());
			}
			else
			{
				m_ptr.reset();
			}
			m_baseOwner = nullptr;
			UpdateGuid();
		}

		void reset(const T* rawPtr)
		{
			VALIDATE_OBJECTPTR_TYPE(T);
			if (rawPtr)
			{
				auto nonConst = const_cast<T*>(rawPtr);
				m_ptr = std::static_pointer_cast<T>(nonConst->shared_from_this());
			}
			else
			{
				m_ptr.reset();
			}
			m_baseOwner = nullptr;
			UpdateGuid();
		}

		void reset() noexcept
		{
			m_ptr.reset();
			m_baseOwner.reset();
			m_guid = Guid{};
		}

		bool operator<(const EEObjectPtr<T>& other) const noexcept
		{
			return m_guid < other.m_guid;
		}

		std::weak_ptr<T> ToWeak() const noexcept
		{
			get();
			return std::weak_ptr<T>(m_ptr);
		}

		std::shared_ptr<T> ToShared() const
		{
			get(); // Force the proxy to resolve the object if pointer is invalid
			return m_ptr;
		}

		operator std::shared_ptr<T>() const
		{
			return ToShared();
		}
	};

	template <typename T>
	inline ByteBuffer EEObjectPtr<T>::Serialize() const
	{
		if (m_ptr)
		{
			// We already verified that the type is derived from EEObject, therefore this is safe.
			const EEObject* base = (const EEObject*)m_ptr.get();
			return base->GetGuid().ToBytes();
		}
		if (m_baseOwner)
		{
			return m_baseOwner->GetGuid().ToBytes();
		}
		return m_guid.ToBytes();
	}
}
