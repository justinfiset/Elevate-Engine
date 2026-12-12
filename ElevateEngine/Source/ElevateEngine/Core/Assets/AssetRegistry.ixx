module;

#include <string>
#include <memory>
#include <typeindex>
#include <filesystem>
#include <format>
#include <unordered_map>
#include <unordered_set>
#include <vector>

export module Elevate.Core.Assets.AssetRegistry;

import Elevate.Foundations.Guid;
import Elevate.Foundations.CoreLogger;
import Elevate.Core.Assets.Asset;
import Elevate.Core.Assets.AssetMetadata;

export namespace Elevate
{
	/// ////////////////////////////////////////////
	/// Asset Entry
	/// ////////////////////////////////////////////

	struct AssetEntry
	{
		Guid AssetGuid;
		std::string AssetName;

		/// Primary asset path. For JSON assets this is the asset file itself.
		/// For source-backed assets (models) this is the source file.
		std::filesystem::path FilePath;

		/// Optional versioned metadata file paired with FilePath.
		/// Empty for assets whose file already contains their serialized data.
		std::filesystem::path SidecarPath;

		/// Stable type name used to validate sidecar payloads.
		std::string AssetTypeName;

		std::type_index TypeIndex{typeid(void)};

		bool isOnDisk = false;
		bool isLoaded = false;
		const AssetMetadata* MetaData = nullptr;
		std::shared_ptr<Asset> Instance = nullptr;
	};

	/// ////////////////////////////////////////////
	/// Asset Registry
	/// ////////////////////////////////////////////

	class AssetRegistry
	{
	public:
		static AssetRegistry& Get()
		{
			static AssetRegistry instance;
			return instance;
		}

		static void Init();

		static std::vector<Guid> GetAssetsOfType(std::type_index typeIndex);
		static const AssetEntry* GetEntry(const Guid& guid);

		template <typename T>
		static std::shared_ptr<T> GetAsset(const Guid& guid)
		{
			static_assert(std::is_base_of_v<Asset, T>, "T must derive from Asset");

			if (!guid.IsValid())
			{
				CoreLogger::Error("Could not get asset for invaid guid.");
				return nullptr;
			}

			const Guid resolvedGuid = ResolveAlias(guid);
			if (!s_indexedAssets.contains(resolvedGuid))
			{
				CoreLogger::Error("Asset with GUID {} is not indexed in AssetRegistry.", guid.ToString());
				return nullptr;
			}

			auto& entry = s_indexedAssets.at(resolvedGuid);
			if (entry.isLoaded && entry.Instance)
			{
				return std::dynamic_pointer_cast<T>(entry.Instance);
			}

			if (entry.isOnDisk) // Lazy loading
			{
				std::shared_ptr<Asset> loadedAsset = LoadAssetFromDisk(entry);
				if (loadedAsset)
				{
					entry.Instance = loadedAsset;
					entry.isLoaded = true;
					return std::dynamic_pointer_cast<T>(loadedAsset);
				}
			}

			CoreLogger::Error("Failed to load asset {} from path: {}", guid.ToString(), entry.FilePath.string());
			return nullptr;
		}

		static const AssetMetadata* GetMetaFromExtension(const std::string& extension);
		static const AssetMetadata* GetMetaFromTypeName(const std::string& typeName);
		static const AssetMetadata* GetMetaFromTypeIndex(std::type_index typeIndex);

		/// ////////////////////////////////////////////
		/// Source-backed asset types
		/// ////////////////////////////////////////////

		struct SourceAssetType
		{
			std::type_index TypeIndex{typeid(void)};
			std::string AssetTypeName;
			std::string SidecarExtension;
		};

		/// Registers a source extension (for example ".glb") that is imported by
		/// an engine asset type and described by a sidecar with the same base name.
		static void RegisterSourceAssetType(
			const std::string& sourceExtension, const std::string& assetTypeName, std::type_index typeIndex, const std::string& sidecarExtension);
		static const SourceAssetType* GetSourceTypeFromExtension(const std::string& extension);
		static const AssetMetadata* GetSourceMetaFromExtension(const std::string& extension);
		static std::filesystem::path GetSidecarPathFor(const std::filesystem::path& sourcePath);

		static bool IsPathRegistered(std::filesystem::path path);
		static Guid GetPathGuid(std::filesystem::path path);

		static const std::unordered_map<std::string, AssetMetadata>& GetNameMetas();

		static void RegisterAssetType(AssetMetadata trait);

		static void RegisterAsset(const std::shared_ptr<Asset>& asset);
		static void RegisterAssetOnDisk(const std::shared_ptr<Asset>& asset, const std::filesystem::path& filePath);

		// Lets old saved GUIDs resolve to a newer canonical asset (used for
		// runtime materials whose GUIDs were stabilized after scenes were saved).
		static void RegisterAssetAlias(const Guid& alias, const Guid& target);
		static Guid ResolveAlias(const Guid& guid);

		static void UpdateAssetPath(std::filesystem::path oldPath, std::filesystem::path newPath);
		static void UpdateAssetPathsUnderDirectory(const std::filesystem::path& oldDirectory, const std::filesystem::path& newDirectory);

		static void UnregisterAsset(const Guid& guid);
		static void UnregisterAssetByPath(const std::filesystem::path& path);

		// Asset saving
		static bool SaveAsset(const std::shared_ptr<Asset>& asset);
		static bool SaveAll();

	protected:
		void _Init();
		void RefreshFromDisk();

		Guid ExtractGuidFromFile(std::filesystem::path path);

	private:
		static std::shared_ptr<Asset> LoadAssetFromDisk(const AssetEntry& entry);

		/// Indexes an entry and its paths. Returns false and logs an error when
		/// another asset already owns the same GUID.
		static bool TryIndexEntry(AssetEntry entry);

	private:
		static std::unordered_map<Guid, AssetEntry> s_indexedAssets;
		static std::unordered_map<std::filesystem::path, Guid> s_pathRegistry;
		static std::unordered_map<Guid, Guid> s_assetAliases;

		std::unordered_map<std::string, AssetMetadata> m_nameMeta;		// Key ex: Material
		std::unordered_map<std::string, AssetMetadata> m_extensionMeta; // Key ex: .mat
		std::unordered_map<std::type_index, AssetMetadata> m_typeMeta;

		std::unordered_map<std::string, SourceAssetType> m_sourceExtensionMeta; // Key ex: .obj
		std::unordered_set<std::string> m_sidecarExtensions;					// Key ex: .eemodel
	};
}
