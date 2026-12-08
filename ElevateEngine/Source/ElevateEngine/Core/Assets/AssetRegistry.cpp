module;

#include <cstdio>
#include <cctype>
#include <system_error>
#include <filesystem>
#include <algorithm>
#include <string>
#include <typeindex>
#include <unordered_map>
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
		}

		auto options = fs::directory_options::skip_permission_denied;

		std::error_code ec;
		for (const auto& entry : fs::recursive_directory_iterator(rootPath, options, ec))
		{
			if (!entry.is_regular_file())
			{
				continue;
			}

			std::string extension = entry.path().extension().string();
			std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);

			auto it = m_extensionMeta.find(extension);
			if (it != m_extensionMeta.end())
			{
				const AssetMetadata& typeMeta = it->second;
				Guid guid = ExtractGuidFromFile(entry.path());
				s_indexedAssets[guid] = AssetEntry{.AssetGuid = guid,
					.AssetName = FormatAssetNameForUI(entry),
					.FilePath = entry.path(),
					.TypeIndex = typeMeta.TypeIndex,
					.isOnDisk = true,
					.isLoaded = false,
					.MetaData = &typeMeta,
					.Instance = nullptr};

				fs::path normalizedPath = fs::absolute(entry.path()).lexically_normal();
				s_pathRegistry[normalizedPath] = guid;
			}
		}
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
			s_pathRegistry.erase(fs::absolute(it->second.FilePath).lexically_normal());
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
		fs::path norm = fs::absolute(path).lexically_normal();

		if (auto it = s_pathRegistry.find(norm); it != s_pathRegistry.end())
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

		// Nothing to do if the asset has not changed.
		if (!asset->IsDirty())
		{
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
		const AssetMetadata* meta = entry.MetaData;
		if (!meta)
		{
			CoreLogger::Error(
				"(AssetRegistry::LoadAssetFromDis) : Asset Meta Data was not provided to create asset from disk. Please add the EE_Asset tag to your asset.");
			return nullptr;
		}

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
			CoreLogger::Warn("(AssetRegistry::RegisterAsset) : No metadata found for type {}", asset->GetTypeIndex().name());
			return;
		}

		Guid assetGuid = asset->GetGuid();
		if (s_indexedAssets.contains(assetGuid))
		{
			AssetEntry& entry = s_indexedAssets.at(assetGuid);
			entry.Instance = asset;
			entry.isLoaded = true;
			entry.MetaData = metaData;
		}
		else
		{
			AssetEntry entry{.AssetGuid = assetGuid,
				.AssetName = asset->GetName(),
				.FilePath = "[Runtime Asset]",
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
		Guid assetGuid = asset->GetGuid();

		AssetEntry entry{.AssetGuid = assetGuid,
			.AssetName = FormatAssetNameForUI(filePath),
			.FilePath = filePath,
			.TypeIndex = asset->GetTypeIndex(),
			.isOnDisk = true,
			.isLoaded = true,
			.MetaData = metaData,
			.Instance = asset};

		s_indexedAssets[assetGuid] = entry;

		fs::path normalizedPath = fs::absolute(filePath).lexically_normal();
		s_pathRegistry[normalizedPath] = assetGuid;
	}

	void AssetRegistry::UpdateAssetPath(std::filesystem::path oldPath, std::filesystem::path newPath)
	{
		fs::path oldNorm = fs::absolute(oldPath).lexically_normal();
		fs::path newNorm = fs::absolute(newPath).lexically_normal();

		auto it = s_pathRegistry.find(oldNorm);
		if (it == s_pathRegistry.end())
		{
			return;
		}

		Guid guid = it->second;
		s_pathRegistry.erase(it);
		s_pathRegistry[newNorm] = guid;

		if (auto entryIt = s_indexedAssets.find(guid); entryIt != s_indexedAssets.end())
		{
			entryIt->second.FilePath = newPath;
			entryIt->second.AssetName = FormatAssetNameForUI(newPath);
		}
	}
}
