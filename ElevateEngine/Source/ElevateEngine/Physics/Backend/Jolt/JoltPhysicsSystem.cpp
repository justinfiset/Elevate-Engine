// Keep every textual include before the first module import. Project headers
// that import modules are grouped last; their own textual dependencies are
// included above, so GCC does not reprocess standard/Jolt headers after an
// import. Jolt.h must come first because it defines the platform and compiler
// macros used by every other Jolt header.
#include <Jolt/Jolt.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <functional>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/Memory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>

#include <ElevateEngine/Physics/Public/PhysicsBackend.h>

// Import-bearing headers last.
#include "JoltShapeFactory.h"
#include "JoltPhysicsSystem.h"

import Elevate.Foundations.CoreLogger;
import Elevate.Core.Application.GameContext;
import Elevate.Physics.IPhysicsCollider;
import Elevate.Physics.IPhysicsRigidbody;
import Elevate.Physics.PhysicsSystem;

namespace Elevate
{
	void RegisterPhysicsSystemBackend()
	{
		PhysicsSystem::SetFactory([]() -> std::unique_ptr<PhysicsSystem> { return std::make_unique<Jolt::JoltPhysicsSystem>(); });
	}
}

namespace Elevate::Jolt
{
	namespace
	{
		bool IsFinite(const glm::vec3& value)
		{
			return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
		}

		bool IsFinite(const glm::quat& value)
		{
			return std::isfinite(value.w) && std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
		}

		bool IsSaneTransform(const glm::vec3& position, const glm::quat& rotation)
		{
			return IsFinite(position) && IsFinite(rotation) && glm::abs(position.x) < 1000.0f && glm::abs(position.y) < 1000.0f &&
				   glm::abs(position.z) < 1000.0f;
		}
	}

	///////////////////////////////////////////////////////////////////////
	/// JoltPhysicsSystem
	///////////////////////////////////////////////////////////////////////

	// Connect Jolt with out trace function
	static void TraceImpl(const char* inFMT, ...)
	{
		// Format the message
		va_list list;
		va_start(list, inFMT);
		char buffer[1024];
		vsnprintf(buffer, sizeof(buffer), inFMT, list);
		va_end(list);

		CoreLogger::Trace("[Jolt Physics] {}", buffer);
	}

#ifdef JPH_ENABLE_ASSERTS
	// Callback for asserts, connect this to your own assert handler if you have one
	static bool AssertFailedImpl(const char* inExpression, const char* inMessage, const char* inFile, JPH::uint inLine)
	{
		// Log the error
		CoreLogger::Error("{}:{}: ({}) {}", inFile, inLine, inExpression, (inMessage != nullptr ? inMessage : ""));
		// Breakpoint
		return true;
	};
#endif

	JoltPhysicsSystem::JoltPhysicsSystem()
	{
		s_Instance = this;
	}

	JoltPhysicsSystem::~JoltPhysicsSystem()
	{
		s_Instance = nullptr;
	}

	void JoltPhysicsSystem::Init()
	{
		JPH::RegisterDefaultAllocator();

		// Connect the logger and assertions to our logging system
		JPH::Trace = TraceImpl;

		JPH_IF_ENABLE_ASSERTS(JPH::AssertFailed = AssertFailedImpl;);

		JPH::Factory::sInstance = new JPH::Factory();
		JPH::RegisterTypes();

		constexpr JPH::uint maxBodies = 10240;
		constexpr JPH::uint numBodyMutexes = 0;
		constexpr JPH::uint maxBodyPairs = 65536;
		constexpr JPH::uint maxContactConstraints = 10240;

		m_TempAllocator = new JPH::TempAllocatorImpl(10 * 1024 * 1024);

		m_JobSystem = new JPH::JobSystemThreadPool(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, -1);

		m_PhysicsSystem.Init(
			maxBodies, numBodyMutexes, maxBodyPairs, maxContactConstraints, m_BroadPhaseLayer, m_ObjectVsBroadPhaseLayerFilter, m_ObjectLayerPairFilter);

		m_BodyInterface = &m_PhysicsSystem.GetBodyInterface();

		CoreLogger::Info("Initialized the Jolt Physics engine!");
	}

	void JoltPhysicsSystem::Shutdown()
	{
		m_QueryCapsule = nullptr;
		m_QueryCapsuleRadius = -1.0f;
		m_QueryCapsuleHalfHeight = -1.0f;
		m_dynamicBodyCount = 0;
		m_loggedInvalidTransform = false;

		delete m_JobSystem;
		m_JobSystem = nullptr;

		delete m_TempAllocator;
		m_TempAllocator = nullptr;

		JPH::UnregisterTypes();

		delete JPH::Factory::sInstance;
		JPH::Factory::sInstance = nullptr;
	}

	void JoltPhysicsSystem::Update(float deltaTime)
	{
		if (GetGameState() != GameContextState::Runtime)
		{
			m_accumulator = 0.0f;
			return;
		}

		constexpr float PHYSICS_TIMESTEP = 1.0f / 30.0f;
		constexpr int MAX_STEPS_PER_FRAME = 8;

		// Push transform-driven bodies into Jolt before simulating so the
		// collision world sees the current player position even on frames where
		// no fixed step is due.
		SyncKinematicBodies();

		// A scene with only static/kinematic bodies does not need simulation
		// steps. Broadphase queries still see kinematic bodies because
		// SyncKinematicBodies() updates them every frame. Scan the actual
		// bodies as well so a stale counter can never start the simulation.
		const bool hasDynamicBody = std::any_of(m_Bodies.begin(), m_Bodies.end(), [](const auto& body) { return body.isDynamic; });

		if (m_dynamicBodyCount <= 0 || !hasDynamicBody)
		{
			m_accumulator = 0.0f;
			return;
		}

		m_accumulator += deltaTime;

		int stepCount = 0;
		while (m_accumulator >= PHYSICS_TIMESTEP && stepCount < MAX_STEPS_PER_FRAME)
		{
			m_PhysicsSystem.Update(PHYSICS_TIMESTEP, 1, m_TempAllocator, m_JobSystem);

			m_accumulator -= PHYSICS_TIMESTEP;
			++stepCount;
		}

		// Drop leftover debt instead of spiralling after a long stall.
		if (stepCount == MAX_STEPS_PER_FRAME)
		{
			m_accumulator = 0.0f;
		}

		SyncDynamicBodies();
	}

	JPH::EMotionType GetBodyMotionType(const IPhysicsRigidbody* rigidbody)
	{
		if (rigidbody->IsStatic())
		{
			return JPH::EMotionType::Static;
		}
		return rigidbody->IsKinematic() ? JPH::EMotionType::Kinematic : JPH::EMotionType::Dynamic;
	}

	JPH::ObjectLayer GetObjectLayer(const IPhysicsRigidbody* rigidbody)
	{
		return rigidbody->IsStatic() ? PhysicsLayers::NON_MOVING : PhysicsLayers::MOVING;
	}

	JPH::EActivation GetBodyActivation(const IPhysicsRigidbody* rigidbody)
	{
		return rigidbody->IsStatic() ? JPH::EActivation::DontActivate : JPH::EActivation::Activate;
	}

	void JoltPhysicsSystem::FlushAllBodies()
	{
		m_accumulator = 0.0f;

		while (!m_Bodies.empty())
		{
			RemoveRigidbody(m_Bodies.back().rigidbody);
		}

		m_Bodies.clear();
		m_dynamicBodyCount = 0;
		m_loggedInvalidTransform = false;
	}

	void JoltPhysicsSystem::AddRigidbody(IPhysicsRigidbody* rigidbody)
	{
		if (!rigidbody)
		{
			return;
		}

		// Rigidbody::Awake() runs when Play starts, while colliders already
		// created a body during scene construction. Adding the same component
		// twice put duplicate bodies in Jolt and made sweeps report the
		// player's own duplicate as a wall.
		auto existing = std::find_if(m_Bodies.begin(), m_Bodies.end(), [rigidbody](const auto& body) { return body.rigidbody == rigidbody; });

		if (existing != m_Bodies.end())
		{
			return;
		}

		JPH::StaticCompoundShapeSettings compoundSettings;
		const glm::vec3 position = rigidbody->GetPosition();
		const glm::quat quat = rigidbody->GetRotation();
		const auto& colliders = rigidbody->GetPhysicsColliders();

		if (!IsSaneTransform(position, quat))
		{
			CoreLogger::Warn("Skipping physics body with an invalid transform.");
			return;
		}

		if (colliders.empty())
		{
			return;
		}

		for (const IPhysicsCollider* collider : colliders)
		{
			auto shapeResult = JoltShapeFactory::Create(collider);

			if (!shapeResult)
			{
				CoreLogger::Warn("JoltShapeFactory returned a non valid collider.");
				return;
			}

			const auto& center = collider->GetCenter();
			compoundSettings.AddShape(JPH::Vec3(center.x, center.y, center.z), JPH::Quat::sIdentity(), shapeResult);
		}

		JPH::ShapeSettings::ShapeResult compoundResult = compoundSettings.Create();

		if (compoundResult.HasError())
		{
			CoreLogger::Error("Failed to create Jolt Physics shape: {}", compoundResult.GetError().c_str());
			return;
		}

		const JPH::EMotionType motionType = GetBodyMotionType(rigidbody);
		const bool isDynamic = motionType == JPH::EMotionType::Dynamic;

		JPH::BodyCreationSettings bodySettings(compoundResult.Get(), JPH::RVec3(position.x, position.y, position.z), JPH::Quat(quat.x, quat.y, quat.z, quat.w),
			motionType, GetObjectLayer(rigidbody));

		auto activation = GetBodyActivation(rigidbody);
		auto bodyID = m_BodyInterface->CreateAndAddBody(bodySettings, activation);

		if (bodyID.IsInvalid())
		{
			CoreLogger::Warn("Failed to create Jolt physics body!");
			return;
		}

		JoltPhysicsBody joltBody;
		joltBody.rigidbody = rigidbody;
		joltBody.bodyID = bodyID;
		joltBody.isDynamic = isDynamic;
		m_Bodies.push_back(joltBody);

		if (isDynamic)
		{
			++m_dynamicBodyCount;
		}
	}

	void JoltPhysicsSystem::RemoveRigidbody(IPhysicsRigidbody* rigidbody)
	{
		auto it = std::find_if(m_Bodies.begin(), m_Bodies.end(), [rigidbody](const auto& body) { return body.rigidbody == rigidbody; });

		if (it == m_Bodies.end())
		{
			return;
		}

		const bool wasDynamic = it->isDynamic;

		m_BodyInterface->RemoveBody(it->bodyID);
		m_BodyInterface->DestroyBody(it->bodyID);

		m_Bodies.erase(it);

		if (wasDynamic && m_dynamicBodyCount > 0)
		{
			--m_dynamicBodyCount;
		}
	}

	void JoltPhysicsSystem::RebuildRigidbody(IPhysicsRigidbody* rigidbody)
	{
		RemoveRigidbody(rigidbody);
		AddRigidbody(rigidbody);
	}

	bool JoltPhysicsSystem::SweepCapsule(const glm::vec3& center, const glm::quat& rotation, float radius, float halfHeight, const glm::vec3& direction,
		float distance, PhysicsHit& outHit, const IPhysicsRigidbody* ignoredBody, const IPhysicsRigidbody* ignoredBody2, const IPhysicsRigidbody* ignoredBody3,
		float minNormalY, float maxNormalY)
	{
		if (radius <= 0.0f || halfHeight < 0.0f || distance <= 0.0f || glm::length(direction) <= 0.0001f)
		{
			return false;
		}

		if (!m_QueryCapsule || m_QueryCapsuleRadius != radius || m_QueryCapsuleHalfHeight != halfHeight)
		{
			JPH::CapsuleShapeSettings capsuleSettings(halfHeight, radius);
			auto shapeResult = capsuleSettings.Create();

			if (shapeResult.HasError())
			{
				CoreLogger::Error("Failed to create query capsule: {}", shapeResult.GetError().c_str());
				return false;
			}

			m_QueryCapsule = shapeResult.Get();
			m_QueryCapsuleRadius = radius;
			m_QueryCapsuleHalfHeight = halfHeight;
		}

		const JPH::ShapeRefC& shape = m_QueryCapsule;

		const glm::vec3 normalizedDirection = glm::normalize(direction);
		const JPH::Vec3 jphDirection(normalizedDirection.x * distance, normalizedDirection.y * distance, normalizedDirection.z * distance);
		const JPH::RVec3 jphCenter(center.x, center.y, center.z);
		const JPH::Quat jphRotation(rotation.x, rotation.y, rotation.z, rotation.w);
		const JPH::RMat44 startTransform = JPH::RMat44::sRotationTranslation(jphRotation, jphCenter);
		const JPH::RShapeCast shapeCast = JPH::RShapeCast::sFromWorldTransform(shape.GetPtr(), JPH::Vec3::sOne(), startTransform, jphDirection);

		JPH::ShapeCastSettings settings;
		settings.mActiveEdgeMovementDirection = jphDirection;
		settings.mReturnDeepestPoint = true;

		const auto broadPhaseFilter = m_PhysicsSystem.GetDefaultBroadPhaseLayerFilter(PhysicsLayers::MOVING);
		const auto objectLayerFilter = m_PhysicsSystem.GetDefaultLayerFilter(PhysicsLayers::MOVING);

		JPH::BodyFilter emptyBodyFilter;
		JPH::IgnoreMultipleBodiesFilter ignoredBodiesFilter;
		bool hasIgnoredBodies = false;

		auto addIgnoredBody = [&](const IPhysicsRigidbody* rigidbody)
		{
			if (!rigidbody)
			{
				return;
			}

			for (const auto& body : m_Bodies)
			{
				if (body.rigidbody == rigidbody)
				{
					ignoredBodiesFilter.IgnoreBody(body.bodyID);
					hasIgnoredBodies = true;
					return;
				}
			}
		};

		addIgnoredBody(ignoredBody);
		addIgnoredBody(ignoredBody2);
		addIgnoredBody(ignoredBody3);

		const JPH::BodyFilter& bodyFilter = hasIgnoredBodies ? static_cast<const JPH::BodyFilter&>(ignoredBodiesFilter) : emptyBodyFilter;

		auto runQuery = [&](auto& collector)
		{
			m_PhysicsSystem.GetNarrowPhaseQuery().CastShape(
				shapeCast, settings, JPH::RVec3(0.0, 0.0, 0.0), collector, broadPhaseFilter, objectLayerFilter, bodyFilter);
		};

		const JPH::ShapeCastResult* selectedHit = nullptr;
		const bool hasMinNormalY = minNormalY > -1.0f;
		const bool hasMaxNormalY = maxNormalY < 1.0f;

		if (hasMinNormalY || hasMaxNormalY)
		{
			// Ground and ceiling probes need the first hit in the requested
			// direction, not the first hit overall. A wall beside the capsule
			// can otherwise mask the floor or block a jump.
			JPH::AllHitCollisionCollector<JPH::CastShapeCollector> collector;
			runQuery(collector);
			collector.Sort();

			for (const JPH::ShapeCastResult& candidate : collector.mHits)
			{
				const JPH::Vec3 normal = -candidate.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero());
				if (normal.LengthSq() <= 0.0001f)
				{
					continue;
				}

				const float normalY = normal.GetY();
				if ((!hasMinNormalY || normalY >= minNormalY) && (!hasMaxNormalY || normalY <= maxNormalY))
				{
					selectedHit = &candidate;
					break;
				}
			}
		}
		else
		{
			JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> collector;
			runQuery(collector);

			if (collector.HadHit())
			{
				selectedHit = &collector.mHit;
			}
		}

		if (!selectedHit)
		{
			return false;
		}

		const JPH::ShapeCastResult& hit = *selectedHit;
		const JPH::Vec3 jphNormal = -hit.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero());

		outHit.position = glm::vec3(
			static_cast<float>(hit.mContactPointOn2.GetX()), static_cast<float>(hit.mContactPointOn2.GetY()), static_cast<float>(hit.mContactPointOn2.GetZ()));
		outHit.normal = jphNormal.LengthSq() > 0.0001f ? glm::normalize(glm::vec3(jphNormal.GetX(), jphNormal.GetY(), jphNormal.GetZ())) : -normalizedDirection;
		outHit.distance = hit.mFraction * distance;
		outHit.rigidbody = nullptr;

		for (const auto& body : m_Bodies)
		{
			if (body.bodyID == hit.mBodyID2)
			{
				outHit.rigidbody = body.rigidbody;
				break;
			}
		}

		return true;
	}

	bool JoltPhysicsSystem::Raycast(const glm::vec3& origin, const glm::vec3& direction, float distance, PhysicsHit& outHit,
		const IPhysicsRigidbody* ignoredBody, const IPhysicsRigidbody* ignoredBody2, const IPhysicsRigidbody* ignoredBody3)
	{
		if (distance <= 0.0f || glm::length(direction) <= 0.0001f)
		{
			return false;
		}

		const glm::vec3 normalizedDirection = glm::normalize(direction);
		const JPH::RRayCast ray(JPH::RVec3(origin.x, origin.y, origin.z),
			JPH::Vec3(normalizedDirection.x * distance, normalizedDirection.y * distance, normalizedDirection.z * distance));

		JPH::RayCastSettings settings;

		const auto broadPhaseFilter = m_PhysicsSystem.GetDefaultBroadPhaseLayerFilter(PhysicsLayers::MOVING);
		const auto objectLayerFilter = m_PhysicsSystem.GetDefaultLayerFilter(PhysicsLayers::MOVING);

		JPH::BodyFilter emptyBodyFilter;
		JPH::IgnoreMultipleBodiesFilter ignoredBodiesFilter;
		bool hasIgnoredBodies = false;

		auto addIgnoredBody = [&](const IPhysicsRigidbody* rigidbody)
		{
			if (!rigidbody)
			{
				return;
			}

			for (const auto& body : m_Bodies)
			{
				if (body.rigidbody == rigidbody)
				{
					ignoredBodiesFilter.IgnoreBody(body.bodyID);
					hasIgnoredBodies = true;
					return;
				}
			}
		};

		addIgnoredBody(ignoredBody);
		addIgnoredBody(ignoredBody2);
		addIgnoredBody(ignoredBody3);

		const JPH::BodyFilter& bodyFilter = hasIgnoredBodies ? static_cast<const JPH::BodyFilter&>(ignoredBodiesFilter) : emptyBodyFilter;

		JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> collector;
		m_PhysicsSystem.GetNarrowPhaseQuery().CastRay(ray, settings, collector, broadPhaseFilter, objectLayerFilter, bodyFilter);

		if (!collector.HadHit())
		{
			return false;
		}

		const JPH::RayCastResult& hit = collector.mHit;
		const JPH::RVec3 hitPosition = ray.GetPointOnRay(hit.mFraction);

		outHit.position = glm::vec3(static_cast<float>(hitPosition.GetX()), static_cast<float>(hitPosition.GetY()), static_cast<float>(hitPosition.GetZ()));
		outHit.distance = hit.mFraction * distance;
		outHit.normal = -normalizedDirection;
		outHit.rigidbody = nullptr;

		for (const auto& body : m_Bodies)
		{
			if (body.bodyID == hit.mBodyID)
			{
				outHit.rigidbody = body.rigidbody;
				break;
			}
		}

		// Best-effort surface normal for gameplay feedback/decals.
		JPH::BodyLockRead lock(m_PhysicsSystem.GetBodyLockInterface(), hit.mBodyID);
		if (lock.Succeeded())
		{
			const JPH::Body& body = lock.GetBody();
			const JPH::Vec3 normal = body.GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, hitPosition);
			if (normal.LengthSq() > 0.0001f)
			{
				const JPH::Vec3 n = normal.Normalized();
				outHit.normal = glm::vec3(n.GetX(), n.GetY(), n.GetZ());
			}
		}

		return true;
	}

	void JoltPhysicsSystem::SyncDynamicBodies()
	{
		for (auto& body : m_Bodies)
		{
			IPhysicsRigidbody* rigidbody = body.rigidbody;

			if (!body.isDynamic)
			{
				continue;
			}

			// Fetch the data from jolt
			JPH::Vec3 position;
			JPH::Quat rotation;
			m_BodyInterface->GetPositionAndRotation(body.bodyID, position, rotation);

			const glm::vec3 glmMotionPosition{position.GetX(), position.GetY(), position.GetZ()};
			const glm::quat glmRotation{rotation.GetW(), rotation.GetX(), rotation.GetY(), rotation.GetZ()};

			// Do not copy a runaway Jolt transform into the scene.
			if (!IsSaneTransform(glmMotionPosition, glmRotation))
			{
				if (!m_loggedInvalidTransform)
				{
					CoreLogger::Error("Ignoring invalid dynamic body transform.");
					m_loggedInvalidTransform = true;
				}
				continue;
			}

			m_loggedInvalidTransform = false;

			// Apply the data to the world object through the physics interface.
			rigidbody->SetPosition(glmMotionPosition);
			rigidbody->SetRotation(glmRotation);
		}
	}

	void JoltPhysicsSystem::SyncKinematicBodies()
	{
		for (auto& body : m_Bodies)
		{
			IPhysicsRigidbody* rigidbody = body.rigidbody;

			if (body.isDynamic || rigidbody->IsStatic())
			{
				continue;
			}

			const glm::vec3 position = rigidbody->GetPosition();
			const glm::quat rotation = rigidbody->GetRotation();

			// Jolt asserts in the broadphase when an AABB contains infinities
			// or NaNs. Refuse to push an invalid transform into the sim.
			if (!IsSaneTransform(position, rotation))
			{
				if (!m_loggedInvalidTransform)
				{
					CoreLogger::Error("Skipping invalid kinematic body transform.");
					m_loggedInvalidTransform = true;
				}
				continue;
			}

			m_loggedInvalidTransform = false;

			m_BodyInterface->SetPositionAndRotation(body.bodyID, JPH::RVec3(position.x, position.y, position.z),
				JPH::Quat(rotation.x, rotation.y, rotation.z, rotation.w), JPH::EActivation::Activate);
		}
	}

	///////////////////////////////////////////////////////////////////////
	/// JoltBroadPhaseLayer
	///////////////////////////////////////////////////////////////////////

	JPH::uint JoltBroadPhaseLayer::GetNumBroadPhaseLayers() const
	{
		return BroadPhaseLayers::NUM_LAYERS;
	}

	JPH::BroadPhaseLayer JoltBroadPhaseLayer::GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const
	{
		switch (inLayer)
		{
		case PhysicsLayers::NON_MOVING:
			return BroadPhaseLayers::NON_MOVING;

		case PhysicsLayers::MOVING:
			return BroadPhaseLayers::MOVING;

		default:
			JPH_ASSERT(false);
			return BroadPhaseLayers::NON_MOVING;
		}
	}

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
	const char* JoltBroadPhaseLayer::GetBroadPhaseLayerName(JPH::BroadPhaseLayer inLayer) const
	{
		switch (inLayer.GetValue())
		{
		case BroadPhaseLayers::NON_MOVING.GetValue():
			return "NON_MOVING";

		case BroadPhaseLayers::MOVING.GetValue():
			return "MOVING";

		default:
			return "UNKNOWN";
		}
	}
#endif

	///////////////////////////////////////////////////////////////////////
	/// JoltObjectLayerPairFilter
	///////////////////////////////////////////////////////////////////////

	bool JoltObjectLayerPairFilter::ShouldCollide(JPH::ObjectLayer inObject1, JPH::ObjectLayer inObject2) const
	{
		switch (inObject1)
		{
		case PhysicsLayers::NON_MOVING:
			return inObject2 == PhysicsLayers::MOVING;

		case PhysicsLayers::MOVING:
			return inObject2 == PhysicsLayers::NON_MOVING || inObject2 == PhysicsLayers::MOVING;

		default:
			JPH_ASSERT(false);
			return false;
		}
	}

	///////////////////////////////////////////////////////////////////////
	/// JoltObjectVsBroadPhaseLayerFilter
	///////////////////////////////////////////////////////////////////////

	bool JoltObjectVsBroadPhaseLayerFilter::ShouldCollide(JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const
	{
		switch (inLayer1)
		{
		case PhysicsLayers::NON_MOVING:
			return inLayer2 == BroadPhaseLayers::MOVING;

		case PhysicsLayers::MOVING:
			return inLayer2 == BroadPhaseLayers::NON_MOVING || inLayer2 == BroadPhaseLayers::MOVING;

		default:
			JPH_ASSERT(false);
			return false;
		}
	}
}