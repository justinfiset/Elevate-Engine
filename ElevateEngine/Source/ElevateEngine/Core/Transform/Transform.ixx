module;

#include <memory>

#include <glm/mat4x4.hpp>		  // iwyu: keep
#include <glm/gtc/quaternion.hpp> // iwyu: keep
#include <glm/vec3.hpp>			  // iwyu: keep

export module Elevate.Core.Transform.Transform;

import Elevate.Foundations.Data;
import Elevate.Core.Types.ITypeLayoutProvider;
import Elevate.Core.Types.TypeLayout;
import Elevate.Core.Types.TypeField;

export namespace Elevate
{
	class Transform : public ITypeLayoutProvider
	{
	public:
		Transform();

		void SetPosition(const glm::vec3& pos);
		void SetRotation(const glm::vec3& rot);
		void SetRotationQuat(const glm::quat& rot);
		void SetScale(const glm::vec3& scale);

		glm::vec3& GetPosition()
		{
			return position;
		}
		const glm::vec3& GetPosition() const
		{
			return position;
		}
		glm::vec3 GetRotation() const;
		const glm::quat& GetRotationQuat() const;
		glm::vec3& GetScale()
		{
			return scale;
		}
		const glm::vec3& GetScale() const
		{
			return scale;
		}

		glm::vec3 GetRight() const;
		glm::vec3 GetLeft() const;
		glm::vec3 GetUp() const;
		glm::vec3 GetDown() const;
		glm::vec3 GetBackward() const;
		glm::vec3 GetForward() const;
		glm::vec3 GetGlobalScale() const;

		const glm::mat4& GetModelMatrix() const;
		void UpdateModelMatrix();

		TypeLayout GetLayout() const override
		{
			std::vector<TypeField> fields;

			const auto addField = [this, &fields](const char* name, EngineDataType type, const void* member)
			{
				const size_t offset = static_cast<const char*>(member) - reinterpret_cast<const char*>(this);

				TypeField field(name, type, offset);
				field.data = member;

				field.onChanged = [this]() { m_isDirty = true; };

				fields.push_back(std::move(field));
			};

			addField("Position", EngineDataType::Float3, &position);

			// Expose the quaternion as editable Euler angles.
			m_EulerRotation = GetRotation();

			TypeField rotationField("Rotation", EngineDataType::Float3, &m_EulerRotation);

			rotationField.onChanged = [this]() { const_cast<Transform*>(this)->SetRotation(m_EulerRotation); };

			fields.push_back(std::move(rotationField));

			addField("Scale", EngineDataType::Float3, &scale);

			return TypeLayout(this, "Transform", fields);
		}

	private:
		mutable bool m_isDirty = true;

		mutable glm::vec3 m_EulerRotation{0.0f};

		glm::vec3 position{0.0f};
		glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
		glm::vec3 scale{1.0f};

		glm::mat4 m_ModelMatrix;
	};
}