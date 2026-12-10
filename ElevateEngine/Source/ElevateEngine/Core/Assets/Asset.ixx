module;

#include <string>
#include <cstdint>
#include <filesystem>
#include <utility>

#include <ElevateEngine/Core/Reflection/Reflection.h>

export module Elevate.Core.Assets.Asset;

import Elevate.Core.Objects;
import Elevate.Core.Types.TypeLayout;
import Elevate.Serialization.PropertyField;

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

		/// ////////////////////////////////////////////
		/// Source-backed assets (model sources, ...)
		/// ////////////////////////////////////////////

		/// @brief Absolute path of the source file this asset was created from.
		/// Empty for assets whose asset file is the source itself (JSON assets).
		const std::filesystem::path& GetSourcePath() const
		{
			return m_sourcePath;
		}

		void SetSourcePath(std::filesystem::path sourcePath)
		{
			m_sourcePath = std::move(sourcePath);
		}

		/// @brief Returns the type-specific settings block stored in the sidecar.
		virtual PropertySet GetSidecarSettings() const
		{
			return {};
		}

		/// @brief Applies the type-specific settings block read from the sidecar.
		virtual void SetSidecarSettings(const PropertySet& settings)
		{
			(void)settings;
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
		std::filesystem::path m_sourcePath{};
		std::uint64_t m_revision = 0;
		std::uint64_t m_savedRevision = m_revision;

		END_OBJECT_CUSTOM();
		DECLARE_AUTO_OBJECT_LAYOUT();
	};
}
