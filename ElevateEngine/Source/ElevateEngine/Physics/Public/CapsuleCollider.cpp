module;

#ifdef EE_EDITOR_BUILD
#include <glm/glm.hpp>
#endif

module Elevate.Physics.CapsuleCollider;

#ifdef EE_EDITOR_BUILD
import Elevate.Core.Scene;
import Elevate.Renderer.Debug.DebugRenderer;
#endif

namespace Elevate
{
#ifdef EE_EDITOR_BUILD
	void CapsuleCollider::RenderWhenSelected()
	{
		const auto& transform = gameObject->GetTransform();
		DebugRenderer::AddDebugCapsule(
			GetWorldCenter(),
			m_Shape.GetRadius(),
			m_Shape.GetHalfHeight(),
			s_OutlineColor,
			transform.GetUp()
		);
	}
#endif
}
