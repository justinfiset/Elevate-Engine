module;

#include <vector>
#include <iterator>

module Elevate.Core.Objects.Object;

namespace Elevate
{
	void EEObject::SetGuid(const Guid& guid)
	{
		m_guid = guid;
	}

	void EEObject::SetFromProperties(const PropertySet& props)
	{
		if (!props.empty())
		{
			GetLayout().ApplyState(props);
		}
	}
}