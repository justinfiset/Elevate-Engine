module;

#include <glm/mat4x4.hpp>		  // iwyu: keep
#include <glm/gtc/quaternion.hpp> // iwyu: keep
#include <glm/vec3.hpp>			  // iwyu: keep

export module Elevate.Core.Transform.ITransformable;

import Elevate.Core.Transform.Transform;

export namespace Elevate
{
	/// <summary>
	/// An interface to add all of the methods needed to have a working
	/// transform wrapped by getter and setters
	/// </summary>
	class ITransformable
	{
	public:
		inline Transform& GetTransform()
		{
			return m_Transform;
		}
		inline const Transform& GetTransform() const
		{
			return m_Transform;
		}

		// position
		inline void SetPosition(glm::vec3 pos)
		{
			m_Transform.SetPosition(pos);
			OnSetPosition();
		}
		inline void SetRotation(glm::vec3 rotation)
		{
			m_Transform.SetRotation(rotation);
			OnSetRotation();
		}
		inline void SetRotationQuat(const glm::quat& rotation)
		{
			m_Transform.SetRotationQuat(rotation);
			OnSetRotation();
		}
		inline void SetScale(glm::vec3 scale)
		{
			m_Transform.SetScale(scale);
			OnSetScale();
		}

		inline glm::vec3& GetPosition()
		{
			return m_Transform.GetPosition();
		}
		inline glm::vec3 GetRotation()
		{
			return m_Transform.GetRotation();
		}
		inline const glm::quat& GetRotationQuat()
		{
			return m_Transform.GetRotationQuat();
		}
		inline glm::vec3& GetScale()
		{
			return m_Transform.GetScale();
		}

		inline const glm::mat4& GetModelMatrix() const
		{
			return m_Transform.GetModelMatrix();
		}

	protected:
		// Callbakcs for any objects the inherits
		virtual void OnSetPosition()
		{
		}
		virtual void OnSetRotation()
		{
		}
		virtual void OnSetScale()
		{
		}

	protected:
		Transform m_Transform;
	};
}