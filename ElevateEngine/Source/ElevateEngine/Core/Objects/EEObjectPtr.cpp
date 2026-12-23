module;

#include <memory>

module Elevate.Core.Objects.ObjectPtr;

import Elevate.Foundations.Guid;
import Elevate.Core.Objects.Object;
import Elevate.Core.Assets.AssetReferenceResolver;

namespace Elevate
{
	namespace
	{
		Detail::ObjectResolverFn s_objectResolver = nullptr;
	}

	void Detail::RegisterObjectResolver(ObjectResolverFn resolver)
	{
		s_objectResolver = resolver;
	}

	std::shared_ptr<EEObject> Detail::ResolveAssetHelper(const Guid& guid)
	{
		return Detail::ResolveAssetReference(guid);
	}

	std::shared_ptr<EEObject> Detail::ResolveSceneObjectHelper(const Guid& guid)
	{
		// Prefer scene-object resolver first to avoid noisy "not indexed in
		// AssetRegistry" logs for valid scene references (e.g. GameObject refs).
		if (s_objectResolver)
		{
			if (auto object = s_objectResolver(guid))
			{
				return object;
			}
		}

		return Detail::ResolveAssetReference(guid);
	}
}
