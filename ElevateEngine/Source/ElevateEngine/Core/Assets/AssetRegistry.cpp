module;

#include <cstdio>
#include <cctype>
#include <system_error>
#include <filesystem>
#include <algorithm>
#include <string>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>
#include <tuple>
#include <utility>
#include <vector>
#include <fstream>

#include <rapidjson/filereadstream.h>
#include <rapidjson/document.h>
#include <rapidjson/error/en.h>

module Elevate.Core.Assets.AssetRegistry;

// Foundations
import Elevate.Foundations.Paths;
import Elevate.Foundations.Files;
import Elevate.Foundations.Bytes;

// Core
import Elevate.Core.Assets.Asset;
import Elevate.Core.Assets.AssetSidecar;
import Elevate.Core.Objects.Object;
import Elevate.Core.Types.TypeRegistry;

// Serialization
import Elevate.Serialization.JsonSerializer;
import Elevate.Serialization.PropertyField;

namespace fs = std::filesystem;

namespace Elevate
{
	std::unordered_map<Guid, AssetEntry> AssetRegistry::s_indexedAssets;
	std::unordered_map<std::filesystem::path, Guid> AssetRegistry::s_pathRegistry;
	std::unordered_map<Guid, Guid> AssetRegistry::s_assetAliases;

	namespace
	{
		fs::path NormalizePath(const fs::path& path)
		{
			std::error_code ec;
			fs::path absolutePath = fs::absolute(path, ec);
			if (ec)
			{
				return path.lexically_normal();
			}

			return absolutePath.lexically_normal();
		}

		bool SamePath(const fs::path& left, const fs::path& right)
		{
			if (left.empty() || right.empty())
			{
				return left.empty() && right.empty();
			}

			return NormalizePath(left) == NormalizePath(right);
		}

		std::string NormalizeExtension(std::string extension)
		{
			std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);
			if (!extension.empty() && extension.front() != '.')
			{
				extension.insert(extension.begin(), '.');
			}

			return extension;
		}
	}

	std::string FormatAssetNameForUI(const std::filesystem::path& filePath)
	{
		std::string rawName = filePath.stem().string();

		std::string result;
		result.reserve(rawName.size());

		bool capitalizeNext = true;
		for (char c : rawName)
		{
			if (c == '_' || c == '-')
			{
				result += ' ';
				capitalizeNext = true;
			}
			else
			{
				if (capitalizeNext && std::isalpha(static_cast<unsigned char>(c)))
				{
					result += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
					capitalizeNext = false;
				}
				else
				{
					result += c;
				}
			}
		}

		return result;
	}

	void AssetRegistry::Init()
	{
		Get()._Init();
		CoreLogger::Info("Initialized Asset Registry.");
	}

	void AssetRegistry::RefreshFromDisk()
	{
		fs::path rootPath = Paths::Content();
		if (!fs::exists(rootPath) || !fs::is_directory(rootPath))
		{
			CoreLogger::Error("Content root dir could not be resolved by Asset Registry.");
			return;
		}

		auto options = fs::directory_options::skip_permission_denied;

		struct SourceCandidate
		{
			fs::path Path;
			SourceAssetType Type;
		};

		std::vector<SourceCandidate> sourceCandidates;
		std::vector<fs::path> allSidecars;
		std::unordered_set<fs::path> pairedSidecars;

		std::error_code ec;
		for (const auto& dirEntry : fs::recursive_directory_iterator(rootPath, options, ec))
		{
			if (ec)
			{
				CoreLogger::Warn("AssetRegistry: content scan stopped early: {}", ec.message());
				break;
			}

			if (!dirEntry.is_regular_file())
			{
				continue;
			}

			const fs::path filePath = dirEntry.path();
			const std::string extension = NormalizeExtension(filePath.extension().string());

			// Sidecars are consumed while pairing them with their source file.
			if (m_sidecarExtensions.contains(extension))
			{
				allSidecars.push_back(filePath);
				continue;
			}

			auto sourceIt = m_sourceExtensionMeta.find(extension);
			if (sourceIt != m_sourceExtensionMeta.end())
			{
				sourceCandidates.push_back({filePath, sourceIt->second});
				continue;
			}

			// Classic JSON assets.
			auto it = m_extensionMeta.find(extension);
			if (it != m_extensionMeta.end())
			{
				const AssetMetadata& typeMeta = it->second;
				Guid guid = ExtractGuidFromFile(filePath);

				if (!guid.IsValid())
				{
					CoreLogger::Error("AssetRegistry: '{}' does not contain a valid asset guid and was skipped.", filePath.string());
					continue;
				}

				AssetEntry entry{.AssetGuid = guid,
					.AssetName = FormatAssetNameForUI(filePath),
					.FilePath = filePath,
					.SidecarPath = {},
					.AssetTypeName = typeMeta.TypeName,
					.TypeIndex = typeMeta.TypeIndex,
					.isOnDisk = true,
					.isLoaded = false,
					.MetaData = &typeMeta,
					.Instance = nullptr};

				TryIndexEntry(std::move(entry));
			}
		}

		for (const SourceCandidate& candidate : sourceCandidates)
		{
			const fs::path sidecarPath = AssetSidecar::GetSidecarPath(candidate.Path, candidate.Type.SidecarExtension);
			pairedSidecars.insert(NormalizePath(sidecarPath));

			const TypeRegistry::Entry& typeEntry = TypeRegistry::GetEntry(candidate.Type.TypeIndex);
			const std::string& typeName = candidate.Type.AssetTypeName;

			SidecarData sidecarData;
			std::string error;
			SidecarLoadResult loadResult = AssetSidecar::Load(sidecarPath, sidecarData, &error);

			if (loadResult == SidecarLoadResult::Missing)
			{
				if (!typeEntry.factory)
				{
					CoreLogger::Error(
						"AssetRegistry: cannot create metadata for '{}' because type '{}' has no registered factory.", candidate.Path.string(), typeName);
					continue;
				}

				std::shared_ptr<Asset> defaultAsset = std::dynamic_pointer_cast<Asset>(typeEntry.factory());
				if (!defaultAsset)
				{
					CoreLogger::Error("AssetRegistry: factory for type '{}' did not create an Asset.", typeName);
					continue;
				}

				sidecarData.Version = SidecarData::CurrentVersion;
				sidecarData.AssetGuid = Guid::New();
				sidecarData.AssetType = typeName;
				sidecarData.SourcePath = PathResolver::ToVirtualPath(candidate.Path);
				sidecarData.Settings = defaultAsset->GetSidecarSettings();

				if (!AssetSidecar::Save(sidecarPath, sidecarData, &error))
				{
					CoreLogger::Error("AssetRegistry: failed to create metadata '{}' for '{}': {}", sidecarPath.string(), candidate.Path.string(), error);
					continue;
				}

				CoreLogger::Info("AssetRegistry: created metadata '{}' for '{}'.", sidecarPath.filename().string(), candidate.Path.filename().string());
			}
			else if (loadResult != SidecarLoadResult::Loaded)
			{
				CoreLogger::Error("AssetRegistry: metadata '{}' was skipped ({}). The file was left untouched.", sidecarPath.string(), error);
				continue;
			}
			else if (!typeName.empty() && sidecarData.AssetType != typeName)
			{
				CoreLogger::Error("AssetRegistry: metadata '{}' declares type '{}' but '{}' expects '{}'. The file was left untouched.", sidecarPath.string(),
					sidecarData.AssetType, candidate.Path.filename().string(), typeName);
				continue;
			}

			AssetEntry entry{.AssetGuid = sidecarData.AssetGuid,
				.AssetName = FormatAssetNameForUI(candidate.Path),
				.FilePath = candidate.Path,
				.SidecarPath = sidecarPath,
				.AssetTypeName = typeName,
				.TypeIndex = candidate.Type.TypeIndex,
				.isOnDisk = true,
				.isLoaded = false,
				.MetaData = GetMetaFromTypeIndex(candidate.Type.TypeIndex),
				.Instance = nullptr};

			TryIndexEntry(std::move(entry));
		}

		for (const fs::path& sidecarPath : allSidecars)
		{
			if (!pairedSidecars.contains(NormalizePath(sidecarPath)))
			{
				CoreLogger::Warn("AssetRegistry: orphaned asset metadata '{}' has no matching source file. It was left untouched.", sidecarPath.string());
			}
		}
	}

	bool AssetRegistry::TryIndexEntry(AssetEntry entry)
	{
		if (!entry.AssetGuid.IsValid())
		{
			CoreLogger::Error("AssetRegistry: refusing to index '{}' with an invalid asset guid.", entry.FilePath.string());
			return false;
		}

		auto existing = s_indexedAssets.find(entry.AssetGuid);
		if (existing != s_indexedAssets.end())
		{
			const AssetEntry& other = existing->second;
			if (SamePath(other.FilePath, entry.FilePath) && SamePath(other.SidecarPath, entry.SidecarPath))
			{
				return true;
			}

			CoreLogger::Error(
				"AssetRegistry: GUID collision for {}. '{}' and '{}' share the same asset guid. The second asset was ignored and no file was modified.",
				entry.AssetGuid.ToString(), other.FilePath.string(), entry.FilePath.string());
			return false;
		}

		const fs::path primaryPath = entry.FilePath.empty() ? fs::path{} : NormalizePath(entry.FilePath);
		const fs::path sidecarPath = entry.SidecarPath.empty() ? fs::path{} : NormalizePath(entry.SidecarPath);
		const Guid guid = entry.AssetGuid;

		s_indexedAssets.emplace(guid, std::move(entry));

		if (!primaryPath.empty())
		{
			s_pathRegistry[primaryPath] = guid;
		}

		if (!sidecarPath.empty())
		{
			s_pathRegistry[sidecarPath] = guid;
		}

		return true;
	}

	std::vector<Guid> AssetRegistry::GetAssetsOfType(std::type_index typeIndex)
	{
		std::vector<Guid> guids;
		for (const auto& [guid, entry] : s_indexedAssets)
		{
			if (entry.TypeIndex == typeIndex)
			{
				guids.push_back(guid);
			}
		}
		return guids;
	}

	const AssetEntry* AssetRegistry::GetEntry(const Guid& guid)
	{
		const Guid resolvedGuid = ResolveAlias(guid);
		auto it = s_indexedAssets.find(resolvedGuid);
		if (it != s_indexedAssets.end())
		{
			return &it->second;
		}
		return nullptr;
	}

	Guid AssetRegistry::ResolveAlias(const Guid& guid)
	{
		auto it = s_assetAliases.find(guid);
		return it != s_assetAliases.end() ? it->second : guid;
	}

	void AssetRegistry::RegisterAssetAlias(const Guid& alias, const Guid& target)
	{
		if (!alias.IsValid() || !target.IsValid() || alias == target)
		{
			return;
		}

		if (!s_indexedAssets.contains(target))
		{
			return;
		}

		s_assetAliases[alias] = target;
	}

	void AssetRegistry::UnregisterAsset(const Guid& guid)
	{
		auto it = s_indexedAssets.find(guid);
		if (it == s_indexedAssets.end())
		{
			return;
		}

		if (it->second.isOnDisk)
		{
			if (!it->second.FilePath.empty())
			{
				s_pathRegistry.erase(NormalizePath(it->second.FilePath));
			}

			if (!it->second.SidecarPath.empty())
			{
				s_pathRegistry.erase(NormalizePath(it->second.SidecarPath));
			}
		}

		s_indexedAssets.erase(it);

		for (auto aliasIt = s_assetAliases.begin(); aliasIt != s_assetAliases.end();)
		{
			if (aliasIt->second == guid)
			{
				aliasIt = s_assetAliases.erase(aliasIt);
			}
			else
			{
				++aliasIt;
			}
		}
	}

	void AssetRegistry::UnregisterAssetByPath(const std::filesystem::path& path)
	{
		if (auto it = s_pathRegistry.find(NormalizePath(path)); it != s_pathRegistry.end())
		{
			UnregisterAsset(it->second);
		}
	}

	bool AssetRegistry::SaveAsset(const std::shared_ptr<Asset>& asset)
	{
		if (!asset)
		{
			CoreLogger::Error("(AssetRegistry::SaveAsset): Cannot save a null asset.");
			return false;
		}

		const Guid guid = ResolveAlias(asset->GetGuid());
		auto it = s_indexedAssets.find(guid);

		if (it == s_indexedAssets.end())
		{
			CoreLogger::Error("(AssetRegistry::SaveAsset): Asset {} is not registered.", guid.ToString());
			return false;
		}

		AssetEntry& entry = it->second;

		if (!entry.isOnDisk || entry.FilePath.empty())
		{
			CoreLogger::Warn("(AssetRegistry::SaveAsset): Asset '{}' has no disk location. Use Save As instead.", entry.AssetName);
			return false;
		}

		if (entry.TypeIndex != asset->GetTypeIndex())
		{
			CoreLogger::Error("(AssetRegistry::SaveAsset): Asset type does not match its registry entry.");
			return false;
		}

		// A source-backed asset must never serialize its envelope into the
		// source file (for example a .glb). Its metadata belongs to a sidecar.
		if (!asset->GetSourcePath().empty() && entry.SidecarPath.empty())
		{
			CoreLogger::Error(
				"(AssetRegistry::SaveAsset): Source-backed asset '{}' has no metadata sidecar. The source file was left untouched.", entry.AssetName);
			return false;
		}

		// Nothing to do if the asset has not changed.
		if (!asset->IsDirty())
		{
			return true;
		}

		// Source-backed assets are saved through their versioned sidecar.
		if (!entry.SidecarPath.empty())
		{
			SidecarData sidecarData;
			sidecarData.Version = SidecarData::CurrentVersion;
			sidecarData.AssetGuid = guid;
			sidecarData.AssetType = entry.AssetTypeName;
			sidecarData.SourcePath = PathResolver::ToVirtualPath(entry.FilePath);
			sidecarData.Settings = asset->GetSidecarSettings();

			std::string error;
			if (!AssetSidecar::Save(entry.SidecarPath, sidecarData, &error))
			{
				CoreLogger::Error("(AssetRegistry::SaveAsset): Failed to save metadata '{}': {}", entry.SidecarPath.string(), error);
				return false;
			}

			entry.Instance = asset;
			entry.isLoaded = true;
			asset->MarkSaved();
			CoreLogger::Info("Saved asset metadata '{}'.", entry.SidecarPath.string());
			return true;
		}

		// Serialize the asset.
		JsonSerializer serializer;
		std::string content;

		if (!serializer.Serialize(asset->GetProperties(), content))
		{
			CoreLogger::Error("(AssetRegistry::SaveAsset): Failed to serialize asset '{}'.", entry.AssetName);
			return false;
		}

		std::ofstream outFile(entry.FilePath, std::ios::binary | std::ios::trunc);

		if (!outFile.is_open())
		{
			CoreLogger::Error("(AssetRegistry::SaveAsset): Failed to open '{}' for writing.", entry.FilePath.string());
			return false;
		}

		outFile.write(content.data(), static_cast<std::streamsize>(content.size()));
		outFile.flush();

		if (!outFile.good())
		{
			CoreLogger::Error("(AssetRegistry::SaveAsset): Failed to write asset '{}'.", entry.FilePath.string());
			return false;
		}

		outFile.close();

		if (outFile.fail())
		{
			CoreLogger::Error("(AssetRegistry::SaveAsset): Failed to close asset file '{}'.", entry.FilePath.string());
			return false;
		}

		entry.Instance = asset;
		entry.isLoaded = true;

		asset->MarkSaved();
		CoreLogger::Info("Saved asset '{}'.", entry.AssetName);

		return true;
	}

	bool AssetRegistry::SaveAll()
	{
		bool success = true;

		for (auto& [guid, entry] : s_indexedAssets)
		{
			if (!entry.isLoaded || !entry.Instance)
			{
				continue;
			}

			if (!entry.Instance->IsDirty())
			{
				continue;
			}

			if (!SaveAsset(entry.Instance))
			{
				success = false;
			}
		}

		return success;
	}

	void AssetRegistry::_Init()
	{
		RefreshFromDisk();
	}

	Guid AssetRegistry::ExtractGuidFromFile(std::filesystem::path path)
	{
		FILE* fp = fopen(path.string().c_str(), "r");
		if (!fp)
		{
			CoreLogger::Error("Cannot open Asset JSON file : {}", path.string());
			return Guid{};
		}

		char readBuffer[65536];
		rapidjson::FileReadStream is(fp, readBuffer, sizeof(readBuffer));

		rapidjson::Document doc;
		doc.ParseStream(is);
		fclose(fp);

		if (doc.HasParseError())
		{
			CoreLogger::Error("Erreur parsing JSON : %s", rapidjson::GetParseError_En(doc.GetParseError()));
			return Guid{};
		}

		if (doc.HasMember(EEObject::GuidFieldName) && doc[EEObject::GuidFieldName].IsString())
		{
			std::string res = doc[EEObject::GuidFieldName].GetString();
			CoreLogger::Trace("Found asset with GUID : {}", res);
			return Guid::FromString(res);
		}
		else
		{
			CoreLogger::Error("Could not find valid guid key in JSON file.");
		}

		return Guid{};
	}

	std::shared_ptr<Asset> AssetRegistry::LoadAssetFromDisk(const AssetEntry& entry)
	{
		auto& typeEntry = TypeRegistry::GetEntry(entry.TypeIndex);
		if (!typeEntry.factory)
		{
			CoreLogger::Error("(AssetRegistry::LoadAssetFromDisk) : No factory registered for type {}. Object cannot be instantiated.", typeEntry.name);
			return nullptr;
		}

		std::shared_ptr<EEObject> rawObject = typeEntry.factory();
		std::shared_ptr<Asset> asset = std::dynamic_pointer_cast<Asset>(rawObject);
		if (!asset)
		{
			CoreLogger::Error("(AssetRegistry::LoadAssetFromDisk) : Type {} derives from EEObject but NOT from Asset.", typeEntry.name);
			return nullptr;
		}

		// Source-backed assets store their GUID and settings in a sidecar.
		if (!entry.SidecarPath.empty())
		{
			SidecarData sidecarData;
			std::string error;
			const SidecarLoadResult result = AssetSidecar::Load(entry.SidecarPath, sidecarData, &error);
			if (result != SidecarLoadResult::Loaded)
			{
				CoreLogger::Error("(AssetRegistry::LoadAssetFromDisk) : Metadata '{}' could not be loaded ({}).", entry.SidecarPath.string(), error);
				return nullptr;
			}

			if (!entry.AssetTypeName.empty() && sidecarData.AssetType != entry.AssetTypeName)
			{
				CoreLogger::Error("(AssetRegistry::LoadAssetFromDisk) : Metadata '{}' declares type '{}' but '{}' was expected.", entry.SidecarPath.string(),
					sidecarData.AssetType, entry.AssetTypeName);
				return nullptr;
			}

			asset->SetGuid(entry.AssetGuid);
			asset->SetSourcePath(entry.FilePath);
			asset->SetSidecarSettings(sidecarData.Settings);
			asset->OnLoad();

			return asset;
		}

		const AssetMetadata* meta = entry.MetaData;
		if (!meta)
		{
			CoreLogger::Error(
				"(AssetRegistry::LoadAssetFromDisk) : Asset Meta Data was not provided to create asset from disk. Please add the EE_Asset tag to your asset.");
			return nullptr;
		}

		JsonSerializer serializer;
		PropertySet props;

		std::string diskContent = Files::GetFileContent(entry.FilePath.string());
		serializer.Deserialize(ByteUtils::FromString(diskContent), props);
		asset->SetFromProperties(props);

		asset->SetGuid(entry.AssetGuid);
		asset->OnLoad();

		return asset;
	}

	const AssetMetadata* AssetRegistry::GetMetaFromExtension(const std::string& extension)
	{
		auto it = Get().m_extensionMeta.find(extension);
		return (it != Get().m_extensionMeta.end()) ? &it->second : nullptr;
	}

	const AssetMetadata* AssetRegistry::GetMetaFromTypeIndex(std::type_index typeIndex)
	{
		auto it = Get().m_typeMeta.find(typeIndex);
		return (it != Get().m_typeMeta.end()) ? &it->second : nullptr;
	}

	bool AssetRegistry::IsPathRegistered(std::filesystem::path path)
	{
		fs::path normalizedPath = fs::absolute(path).lexically_normal();
		return s_pathRegistry.find(normalizedPath) != s_pathRegistry.end();
	}

	Guid AssetRegistry::GetPathGuid(std::filesystem::path path)
	{
		fs::path normalizedPath = fs::absolute(path).lexically_normal();
		auto it = s_pathRegistry.find(normalizedPath);
		return (it != s_pathRegistry.end()) ? it->second : Guid{};
	}

	const std::unordered_map<std::string, AssetMetadata>& AssetRegistry::GetNameMetas()
	{
		return Get().m_nameMeta;
	}

	const AssetMetadata* AssetRegistry::GetMetaFromTypeName(const std::string& typeName)
	{
		auto it = Get().m_nameMeta.find(typeName);
		return (it != Get().m_nameMeta.end()) ? &it->second : nullptr;
	}

	void AssetRegistry::RegisterSourceAssetType(
		const std::string& sourceExtension, const std::string& assetTypeName, std::type_index typeIndex, const std::string& sidecarExtension)
	{
		AssetRegistry& instance = Get();
		const std::string extension = NormalizeExtension(sourceExtension);
		const std::string sidecar = NormalizeExtension(sidecarExtension);

		if (extension.empty() || sidecar.empty() || assetTypeName.empty())
		{
			CoreLogger::Error("(AssetRegistry::RegisterSourceAssetType) : Invalid source asset type registration.");
			return;
		}

		instance.m_sourceExtensionMeta[extension] = SourceAssetType{typeIndex, assetTypeName, sidecar};
		instance.m_sidecarExtensions.insert(sidecar);
	}

	const AssetRegistry::SourceAssetType* AssetRegistry::GetSourceTypeFromExtension(const std::string& extension)
	{
		auto it = Get().m_sourceExtensionMeta.find(NormalizeExtension(extension));
		return (it != Get().m_sourceExtensionMeta.end()) ? &it->second : nullptr;
	}

	const AssetMetadata* AssetRegistry::GetSourceMetaFromExtension(const std::string& extension)
	{
		const SourceAssetType* sourceType = GetSourceTypeFromExtension(extension);
		if (!sourceType)
		{
			return nullptr;
		}

		return GetMetaFromTypeIndex(sourceType->TypeIndex);
	}

	std::filesystem::path AssetRegistry::GetSidecarPathFor(const std::filesystem::path& sourcePath)
	{
		const SourceAssetType* sourceType = GetSourceTypeFromExtension(sourcePath.extension().string());
		if (!sourceType)
		{
			return {};
		}

		return AssetSidecar::GetSidecarPath(sourcePath, sourceType->SidecarExtension);
	}

	void AssetRegistry::RegisterAssetType(AssetMetadata trait)
	{
		auto& instance = Get();
		instance.m_nameMeta[trait.TypeName] = trait;

		// Lower the ext to standardize
		std::string ext = trait.Extension;
		std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
		instance.m_extensionMeta[ext] = trait;

		instance.m_typeMeta[trait.TypeIndex] = trait;
	}

	void AssetRegistry::RegisterAsset(const std::shared_ptr<Asset>& asset)
	{
		if (!asset)
		{
			CoreLogger::Error("(AssetRegistry::RegisterAsset) : Tried to register a nullptr Asset in the Asset Registry.");
			return;
		}

		const AssetMetadata* metaData = GetMetaFromTypeIndex(asset->GetTypeIndex());
		if (!metaData)
		{
			// Editor asset metadata is only registered in editor builds (EE_Asset tags).
			// Runtime-only assets (e.g. built-in shaders/materials) can still be indexed
			// without metadata so they remain resolvable by GUID.
			CoreLogger::Trace("(AssetRegistry::RegisterAsset) : No asset metadata for type {} (runtime registration).", asset->GetTypeIndex().name());
		}

		Guid assetGuid = asset->GetGuid();
		if (s_indexedAssets.contains(assetGuid))
		{
			AssetEntry& entry = s_indexedAssets.at(assetGuid);
			entry.Instance = asset;
			entry.isLoaded = true;
			if (metaData)
			{
				entry.MetaData = metaData;
				entry.AssetTypeName = metaData->TypeName;
			}
		}
		else
		{
			AssetEntry entry{.AssetGuid = assetGuid,
				.AssetName = asset->GetName(),
				.FilePath = "[Runtime Asset]",
				.SidecarPath = {},
				.AssetTypeName = metaData ? metaData->TypeName : std::string{},
				.TypeIndex = asset->GetTypeIndex(),
				.isOnDisk = false,
				.isLoaded = true,
				.MetaData = metaData};
			entry.AssetName = asset->GetName();
			entry.Instance = asset;
			s_indexedAssets[assetGuid] = entry;
		}
	}

	void AssetRegistry::RegisterAssetOnDisk(const std::shared_ptr<Asset>& asset, const std::filesystem::path& filePath)
	{
		if (!asset)
		{
			CoreLogger::Error("(AssetRegistry::RegisterAssetOnDisk) : Tried to register a nullptr Asset.");
			return;
		}

		const AssetMetadata* metaData = GetMetaFromTypeIndex(asset->GetTypeIndex());
		const Guid assetGuid = asset->GetGuid();

		if (auto existing = s_indexedAssets.find(assetGuid); existing != s_indexedAssets.end())
		{
			if (!SamePath(existing->second.FilePath, filePath))
			{
				CoreLogger::Error("AssetRegistry: refusing to register '{}' because GUID {} already belongs to '{}'. No file was modified.", filePath.string(),
					assetGuid.ToString(), existing->second.FilePath.string());
				return;
			}

			AssetEntry& entry = existing->second;
			entry.AssetName = FormatAssetNameForUI(filePath);
			entry.FilePath = filePath;
			entry.TypeIndex = asset->GetTypeIndex();
			entry.AssetTypeName = metaData ? metaData->TypeName : std::string{};
			entry.isOnDisk = true;
			entry.isLoaded = true;
			entry.MetaData = metaData;
			entry.Instance = asset;
			s_pathRegistry[NormalizePath(filePath)] = assetGuid;
			return;
		}

		AssetEntry entry{.AssetGuid = assetGuid,
			.AssetName = FormatAssetNameForUI(filePath),
			.FilePath = filePath,
			.SidecarPath = {},
			.AssetTypeName = metaData ? metaData->TypeName : std::string{},
			.TypeIndex = asset->GetTypeIndex(),
			.isOnDisk = true,
			.isLoaded = true,
			.MetaData = metaData,
			.Instance = asset};

		TryIndexEntry(std::move(entry));
	}

	void AssetRegistry::UpdateAssetPath(std::filesystem::path oldPath, std::filesystem::path newPath)
	{
		const fs::path oldNorm = NormalizePath(oldPath);
		const fs::path newNorm = NormalizePath(newPath);

		auto it = s_pathRegistry.find(oldNorm);
		if (it == s_pathRegistry.end())
		{
			return;
		}

		const Guid guid = it->second;
		auto entryIt = s_indexedAssets.find(guid);
		if (entryIt == s_indexedAssets.end())
		{
			s_pathRegistry.erase(it);
			return;
		}

		AssetEntry& entry = entryIt->second;
		const fs::path oldSidecar = entry.SidecarPath;

		if (!entry.SidecarPath.empty() && oldNorm == NormalizePath(entry.FilePath))
		{
			// The source file moved: keep the sidecar paired by base name.
			const std::string sidecarExtension = entry.SidecarPath.extension().string();
			entry.FilePath = newPath;
			entry.SidecarPath = AssetSidecar::GetSidecarPath(newPath, sidecarExtension);
		}
		else if (!entry.SidecarPath.empty() && oldNorm == NormalizePath(entry.SidecarPath))
		{
			entry.SidecarPath = newPath;
		}
		else
		{
			entry.FilePath = newPath;
		}

		s_pathRegistry.erase(oldNorm);
		if (!oldSidecar.empty())
		{
			s_pathRegistry.erase(NormalizePath(oldSidecar));
		}

		s_pathRegistry[newNorm] = guid;
		if (!entry.SidecarPath.empty())
		{
			s_pathRegistry[NormalizePath(entry.SidecarPath)] = guid;
		}

		entry.AssetName = FormatAssetNameForUI(entry.FilePath);
	}

	void AssetRegistry::UpdateAssetPathsUnderDirectory(const std::filesystem::path& oldDirectory, const std::filesystem::path& newDirectory)
	{
		const fs::path oldNorm = NormalizePath(oldDirectory);
		const fs::path newNorm = NormalizePath(newDirectory);

		// Copy keys first because UpdateAssetPath mutates s_pathRegistry.
		std::vector<std::pair<fs::path, fs::path>> moves;
		for (const auto& [path, guid] : s_pathRegistry)
		{
			(void)guid;
			const std::string pathStr = path.generic_string();
			const std::string oldStr = oldNorm.generic_string();
			if (pathStr == oldStr || pathStr.rfind(oldStr + "/", 0) == 0)
			{
				std::filesystem::path relative = std::filesystem::relative(path, oldNorm);
				moves.emplace_back(path, newNorm / relative);
			}
		}

		// Avoid duplicate updates (file path and sidecar path map to same guid/entry but are separate keys).
		std::sort(moves.begin(), moves.end(), [](const auto& a, const auto& b) { return a.first.string() < b.first.string(); });
		moves.erase(std::unique(moves.begin(), moves.end(), [](const auto& a, const auto& b) { return a.first == b.first; }), moves.end());

		for (const auto& [from, to] : moves)
		{
			UpdateAssetPath(from, to);
		}
	}
}
