module;

#include <cstdint>
#include <filesystem>
#include <string>

export module Elevate.Core.Assets.AssetSidecar;

import Elevate.Foundations.Guid;
import Elevate.Serialization.PropertyField;

export namespace Elevate
{
	/// ////////////////////////////////////////////
	/// Generic asset sidecar metadata
	/// ////////////////////////////////////////////

	/**
	 * Versioned payload stored next to a source file (for example Robot.glb ->
	 * Robot.eemodel). The settings block is intentionally untyped so that this
	 * layer stays independent from renderer/import types.
	 */
	struct SidecarData
	{
		static constexpr std::uint32_t CurrentVersion = 1;

		std::uint32_t Version = CurrentVersion;
		Guid AssetGuid{};
		std::string AssetType;
		std::string SourcePath;
		PropertySet Settings;
	};

	enum class SidecarLoadResult
	{
		Loaded,
		Missing,
		Malformed,
		UnsupportedVersion,
		InvalidGuid
	};

	class AssetSidecar
	{
	public:
		/// Builds the sidecar path that shares the source file's base name.
		static std::filesystem::path GetSidecarPath(const std::filesystem::path& sourcePath, const std::string& sidecarExtension);

		static SidecarLoadResult Load(const std::filesystem::path& sidecarPath, SidecarData& out, std::string* error = nullptr);
		static bool Save(const std::filesystem::path& sidecarPath, const SidecarData& data, std::string* error = nullptr);
	};
}
