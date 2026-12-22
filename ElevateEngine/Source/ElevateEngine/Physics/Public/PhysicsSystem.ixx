module;

#include <ElevateEngine/Physics/Public/PhysicsBackend.h>
#include <functional>
#include <memory>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

export module Elevate.Physics.PhysicsSystem;

// The backend depends on this narrow interface instead of the Rigidbody
// component: Rigidbody's implementation needs PhysicsSystem, so importing
// Rigidbody here would create a module purview cycle under GCC.
import Elevate.Physics.IPhysicsRigidbody;

export namespace Elevate
{
	struct PhysicsHit
	{
		glm::vec3 position = {0.0f, 0.0f, 0.0f};
		glm::vec3 normal = {0.0f, 1.0f, 0.0f};
		float distance = 0.0f;
		const IPhysicsRigidbody* rigidbody = nullptr;
	};

	class PhysicsSystem
	{
	public:
		using Factory = std::function<std::unique_ptr<PhysicsSystem>()>;

		static void SetFactory(Factory factory)
		{
			s_factory = factory;
		}

		static std::unique_ptr<PhysicsSystem> Create()
		{
			RegisterPhysicsSystemBackend();
			return s_factory ? s_factory() : nullptr;
		}

		static PhysicsSystem& Get();
		virtual ~PhysicsSystem() = default;

		static bool IsInitialized();

		virtual void Init() = 0;
		virtual void Shutdown() = 0;
		virtual void Update(float deltaTime) = 0;

		virtual void FlushAllBodies() = 0;
		virtual void AddRigidbody(IPhysicsRigidbody* rigidbody) = 0;
		virtual void RemoveRigidbody(IPhysicsRigidbody* rigidbody) = 0;
		virtual void RebuildRigidbody(IPhysicsRigidbody* rigidbody) = 0;

		virtual bool SweepCapsule(const glm::vec3& center, const glm::quat& rotation, float radius, float halfHeight, const glm::vec3& direction,
			float distance, PhysicsHit& outHit, const IPhysicsRigidbody* ignoredBody = nullptr, const IPhysicsRigidbody* ignoredBody2 = nullptr,
			const IPhysicsRigidbody* ignoredBody3 = nullptr, float minNormalY = -2.0f, float maxNormalY = 2.0f) = 0;

		virtual bool Raycast(const glm::vec3& origin, const glm::vec3& direction, float distance, PhysicsHit& outHit,
			const IPhysicsRigidbody* ignoredBody = nullptr, const IPhysicsRigidbody* ignoredBody2 = nullptr,
			const IPhysicsRigidbody* ignoredBody3 = nullptr) = 0;

	protected:
		static PhysicsSystem* s_Instance;

	private:
		inline static Factory s_factory = nullptr;
	};
}
