module;

module Elevate.Core.Reflection.ReflectionTags;

import Elevate.Core.Assets.AssetMetadata;
import Elevate.Core.Assets.AssetTagRegistration;

namespace Elevate
{
	AssetTag::AssetTag(const AssetMetadata& meta)
	{
		Meta = meta;
		// Runtime builds also need asset metadata so file-backed assets can be
		// indexed and resolved by GUID (e.g. Wwise events and materials).
		Detail::RegisterAssetTypeForTag(meta);
	}
}
