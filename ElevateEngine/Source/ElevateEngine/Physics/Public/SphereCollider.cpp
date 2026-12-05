module;

#ifdef EE_EDITOR_BUILD
#include <glm/glm.hpp>
#endif

module Elevate.Physics.SphereCollider;

#ifdef EE_EDITOR_BUILD
import Elevate.Core.Scene;
import Elevate.Renderer.Debug.DebugRenderer;
#endif

namespace Elevate
{
#ifdef EE_EDITOR_BUILD
	void SphereCollider::RenderWhenSelected()
	{
		DebugRenderer::AddDebugSphere(GetWorldCenter(), m_Shape.GetRadius(), s_OutlineColor);
	}
#endif
}
