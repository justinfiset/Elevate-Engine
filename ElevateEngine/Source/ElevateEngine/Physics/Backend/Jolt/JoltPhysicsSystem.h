#pragma once

#include <cstdint>
#include <vector>

#include <Jolt/Jolt.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

import Elevate.Physics.IPhysicsRigidbody;
import Elevate.Physics.PhysicsSystem;

namespace Elevate::Jolt
{
	// Small struct to link an Elevate physics body with Jolt's system.
	struct JoltPhysicsBody
	{
		IPhysicsRigidbody* rigidbody = nullptr;
		JPH::BodyID bodyID;

		// Remember the motion type used when the body was created. The
		// component's type can change before RebuildRigidbody() runs, so
		// reading it again during removal would miscount dynamic bodies.
		bool isDynamic = false;
	};

	///////////////////////////////////////////////////////////////////////
	/// JoltBroadPhaseLayer
	///////////////////////////////////////////////////////////////////////

	namespace PhysicsLayers
	{
		static constexpr JPH::ObjectLayer NON_MOVING = 0;
		static constexpr JPH::ObjectLayer MOVING = 1;

		static constexpr uint8_t NUM_LAYERS = 2;
	}

	namespace BroadPhaseLayers
	{
		static constexpr JPH::BroadPhaseLayer NON_MOVING(0);
		static constexpr JPH::BroadPhaseLayer MOVING(1);

		static constexpr uint8_t NUM_LAYERS = 2;
	}

	class JoltBroadPhaseLayer final : public JPH::BroadPhaseLayerInterface
	{
	public:
		JPH::uint GetNumBroadPhaseLayers() const override;

		JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const override;

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
		const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer inLayer) const override;
#endif
	};

	///////////////////////////////////////////////////////////////////////
	/// JoltObjectLayerPairFilter
	///////////////////////////////////////////////////////////////////////

	class JoltObjectLayerPairFilter final : public JPH::ObjectLayerPairFilter
	{
	public:
		bool ShouldCollide(JPH::ObjectLayer inObject1, JPH::ObjectLayer inObject2) const override;
	};

	///////////////////////////////////////////////////////////////////////
	/// JoltObjectVsBroadPhaseLayerFilter
	///////////////////////////////////////////////////////////////////////

	class JoltObjectVsBroadPhaseLayerFilter final : public JPH::ObjectVsBroadPhaseLayerFilter
	{
	public:
		bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const override;
	};

	///////////////////////////////////////////////////////////////////////
	/// JoltPhysicsSystem
	///////////////////////////////////////////////////////////////////////

	class JoltPhysicsSystem final : public PhysicsSystem
	{
	public:
		JoltPhysicsSystem();
		~JoltPhysicsSystem();

		void Init() override;
		void Shutdown() override;
		void Update(float deltaTime) override;

		void FlushAllBodies() override;
		void AddRigidbody(IPhysicsRigidbody* rigidbody) override;
		void RemoveRigidbody(IPhysicsRigidbody* rigidbody) override;
		void RebuildRigidbody(IPhysicsRigidbody* rigidbody) override;

		bool SweepCapsule(const glm::vec3& center, const glm::quat& rotation, float radius, float halfHeight, const glm::vec3& direction, float distance,
			PhysicsHit& outHit, const IPhysicsRigidbody* ignoredBody = nullptr, const IPhysicsRigidbody* ignoredBody2 = nullptr,
			const IPhysicsRigidbody* ignoredBody3 = nullptr, float minNormalY = -2.0f, float maxNormalY = 2.0f) override;

		bool Raycast(const glm::vec3& origin, const glm::vec3& direction, float distance, PhysicsHit& outHit, const IPhysicsRigidbody* ignoredBody = nullptr,
			const IPhysicsRigidbody* ignoredBody2 = nullptr, const IPhysicsRigidbody* ignoredBody3 = nullptr) override;

	private:
		/// <summary>
		/// Syncs all of the rigidbodies positions to the positions calculated by
		/// the Jolt physics system.
		/// </summary>
		void SyncDynamicBodies();

		void SyncKinematicBodies();

		std::vector<JoltPhysicsBody> m_Bodies;

		JPH::PhysicsSystem m_PhysicsSystem;

		JoltBroadPhaseLayer m_BroadPhaseLayer;
		JoltObjectLayerPairFilter m_ObjectLayerPairFilter;
		JoltObjectVsBroadPhaseLayerFilter m_ObjectVsBroadPhaseLayerFilter;

		JPH::BodyInterface* m_BodyInterface = nullptr;

		JPH::TempAllocatorImpl* m_TempAllocator = nullptr;
		JPH::JobSystem* m_JobSystem = nullptr;

		JPH::BodyID m_TestCube;
		JPH::BodyID m_TestFloor;

		float m_accumulator = 0.0f;

		// Reused by NarrowPhaseQuery casts. The controller performs several
		// capsule sweeps per frame, so rebuilding the query shape every time
		// would allocate unnecessarily.
		JPH::ShapeRefC m_QueryCapsule;
		float m_QueryCapsuleRadius = -1.0f;
		float m_QueryCapsuleHalfHeight = -1.0f;

		int m_dynamicBodyCount = 0;
		bool m_loggedInvalidTransform = false;
	};
}
