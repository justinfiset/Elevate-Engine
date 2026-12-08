module;

#include <string>
#include <cstdint>

#include <ElevateEngine/Core/Reflection/Reflection.h>

export module Elevate.Core.Assets.Asset;

import Elevate.Core.Objects;
import Elevate.Core.Types.TypeLayout;

export namespace Elevate
{
	class Asset : public EEObject
	{
		BEGIN_OBJECT(Asset);
		using Super = Asset;

	public:
		Asset() = default;
		virtual ~Asset() = default;

		std::string GetName() const override;
		void SetName(const std::string& name) override;

		virtual void OnLoad()
		{
		}
		virtual void OnUnbind()
		{
		}

		std::uint64_t GetRevision() const
		{
			return m_revision;
		}

		void MarkModified()
		{
			m_revision++;
		}

		bool IsDirty() const
		{
			return m_revision != m_savedRevision;
		}

		void MarkSaved()
		{
			m_savedRevision = m_revision;
		}

	private:
		std::string m_explicitName = "";
		std::uint64_t m_revision = 0;
		std::uint64_t m_savedRevision = m_revision;

		END_OBJECT_CUSTOM();
		DECLARE_AUTO_OBJECT_LAYOUT();
	};
}
