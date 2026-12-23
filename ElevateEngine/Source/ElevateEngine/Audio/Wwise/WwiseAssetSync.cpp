module;

#ifdef EE_EDITOR_BUILD

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <system_error>

#include <ElevateEngine/Audio/Wwise/WwiseItem.h>

#endif // EE_EDITOR_BUILD

module Elevate.Audio.Wwise.AssetSync;

#ifdef EE_EDITOR_BUILD

import Elevate.Core.Assets.AssetRegistry;
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Guid;
import Elevate.Foundations.Paths;
import Elevate.Serialization.JsonSerializer;

namespace Elevate
{
	namespace
	{
		namespace fs = std::filesystem;

		void HashCombine(std::uint64_t& seed, std::uint64_t value)
		{
			seed ^= value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
		}

		std::uint64_t HashString(const std::string& str)
		{
			std::uint64_t hash = 14695981039346656037ULL;
			for (unsigned char c : str)
			{
				hash ^= c;
				hash *= 1099511628211ULL;
			}
			return hash;
		}

		void SyncTreeRecursive(const WwiseItemPtr& node, std::size_t& createdEvents, std::size_t& createdBanks)
		{
			if (!node)
			{
				return;
			}

			if (node->Type == WwiseType::Event)
			{
				const fs::path filePath = (Paths::Content() / "WwiseEvents" / (node->Name + ".wwevent")).lexically_normal();
				const bool existed = AssetRegistry::IsPathRegistered(filePath);
				if (WwiseAssetSync::EnsureEventAsset(node) && !existed)
				{
					++createdEvents;
				}
			}
			else if (node->Type == WwiseType::SoundBank)
			{
				const fs::path filePath = (Paths::Content() / "WwiseSoundBanks" / (node->Name + ".wwbank")).lexically_normal();
				const bool existed = AssetRegistry::IsPathRegistered(filePath);
				if (WwiseAssetSync::EnsureSoundBankAsset(node) && !existed)
				{
					++createdBanks;
				}
			}

			for (const auto& child : node->Children)
			{
				SyncTreeRecursive(child, createdEvents, createdBanks);
			}
		}

		bool TreeNeedsSyncRecursive(const WwiseItemPtr& node)
		{
			if (!node)
			{
				return false;
			}

			if (node->Type == WwiseType::Event && !node->Name.empty())
			{
				const fs::path filePath = (Paths::Content() / "WwiseEvents" / (node->Name + ".wwevent")).lexically_normal();
				if (!AssetRegistry::IsPathRegistered(filePath))
				{
					return true;
				}
				const Guid existingGuid = AssetRegistry::GetPathGuid(filePath);
				const auto existing = AssetRegistry::GetAsset<WwiseEventAsset>(existingGuid);
				if (!existing)
				{
					return true;
				}
				if (existing->GetEventName() != node->Name || (node->ShortID != 0 && existing->GetEventId() != node->ShortID) ||
					(!node->GUID.empty() && existing->GetEventGuid() != node->GUID))
				{
					return true;
				}
			}
			else if (node->Type == WwiseType::SoundBank && !node->Name.empty())
			{
				const fs::path filePath = (Paths::Content() / "WwiseSoundBanks" / (node->Name + ".wwbank")).lexically_normal();
				if (!AssetRegistry::IsPathRegistered(filePath))
				{
					return true;
				}
				const Guid existingGuid = AssetRegistry::GetPathGuid(filePath);
				const auto existing = AssetRegistry::GetAsset<WwiseSoundBankAsset>(existingGuid);
				if (!existing)
				{
					return true;
				}
				const auto bankItem = std::dynamic_pointer_cast<WwiseSoundbank>(node);
				const std::string resolvedBankPath = !node->Path.empty() ? node->Path : (node->Name + ".bnk");
				const bool isInitBank = bankItem ? bankItem->IsInitBank : (node->Name == "Init");
				if (existing->GetBankName() != node->Name || (node->ShortID != 0 && existing->GetBankId() != node->ShortID) ||
					(!node->GUID.empty() && existing->GetBankGuid() != node->GUID) || existing->GetBankPath() != resolvedBankPath ||
					existing->IsInitBank() != isInitBank)
				{
					return true;
				}
			}

			for (const auto& child : node->Children)
			{
				if (TreeNeedsSyncRecursive(child))
				{
					return true;
				}
			}
			return false;
		}
	}

	std::shared_ptr<WwiseEventAsset> WwiseAssetSync::EnsureEventAsset(const WwiseItemPtr& item)
	{
		if (!item || item->Type != WwiseType::Event || item->Name.empty())
		{
			return nullptr;
		}

		std::error_code ec;
		const fs::path eventsDir = Paths::Content() / "WwiseEvents";
		fs::create_directories(eventsDir, ec);
		if (ec)
		{
			CoreLogger::Error("WwiseAssetSync: Failed to create directory '{}': {}", eventsDir.string(), ec.message());
			return nullptr;
		}

		const fs::path filePath = (eventsDir / (item->Name + ".wwevent")).lexically_normal();

		if (AssetRegistry::IsPathRegistered(filePath))
		{
			const Guid existingGuid = AssetRegistry::GetPathGuid(filePath);
			if (auto existing = AssetRegistry::GetAsset<WwiseEventAsset>(existingGuid))
			{
				bool modified = false;
				if (existing->GetEventName() != item->Name)
				{
					existing->SetEventName(item->Name);
					modified = true;
				}
				if (item->ShortID != 0 && existing->GetEventId() != item->ShortID)
				{
					existing->SetEventId(item->ShortID);
					modified = true;
				}
				if (!item->GUID.empty() && existing->GetEventGuid() != item->GUID)
				{
					existing->SetEventGuid(item->GUID);
					modified = true;
				}
				if (modified)
				{
					existing->MarkModified();
					AssetRegistry::SaveAsset(existing);
				}
				return existing;
			}
		}

		auto asset = std::make_shared<WwiseEventAsset>();
		asset->SetEventName(item->Name);
		asset->SetEventId(item->ShortID);
		asset->SetEventGuid(item->GUID);

		JsonSerializer serializer;
		std::string content;
		if (!serializer.Serialize(asset->GetProperties(), content))
		{
			CoreLogger::Error("WwiseAssetSync: Failed to serialize WwiseEventAsset '{}'.", item->Name);
			return nullptr;
		}

		std::ofstream outFile(filePath, std::ios::binary | std::ios::trunc);
		if (!outFile.is_open())
		{
			CoreLogger::Error("WwiseAssetSync: Failed to write '{}'.", filePath.string());
			return nullptr;
		}
		outFile.write(content.data(), static_cast<std::streamsize>(content.size()));
		outFile.close();

		AssetRegistry::RegisterAssetOnDisk(asset, filePath);
		asset->MarkSaved();
		return asset;
	}

	std::shared_ptr<WwiseSoundBankAsset> WwiseAssetSync::EnsureSoundBankAsset(const WwiseItemPtr& item)
	{
		if (!item || item->Type != WwiseType::SoundBank || item->Name.empty())
		{
			return nullptr;
		}

		std::error_code ec;
		const fs::path banksDir = Paths::Content() / "WwiseSoundBanks";
		fs::create_directories(banksDir, ec);
		if (ec)
		{
			CoreLogger::Error("WwiseAssetSync: Failed to create directory '{}': {}", banksDir.string(), ec.message());
			return nullptr;
		}

		const fs::path filePath = (banksDir / (item->Name + ".wwbank")).lexically_normal();
		const auto bankItem = std::dynamic_pointer_cast<WwiseSoundbank>(item);
		const std::string resolvedBankPath = !item->Path.empty() ? item->Path : (item->Name + ".bnk");
		const bool isInitBank = bankItem ? bankItem->IsInitBank : (item->Name == "Init");

		if (AssetRegistry::IsPathRegistered(filePath))
		{
			const Guid existingGuid = AssetRegistry::GetPathGuid(filePath);
			if (auto existing = AssetRegistry::GetAsset<WwiseSoundBankAsset>(existingGuid))
			{
				bool modified = false;
				if (existing->GetBankName() != item->Name)
				{
					existing->SetBankName(item->Name);
					modified = true;
				}
				if (item->ShortID != 0 && existing->GetBankId() != item->ShortID)
				{
					existing->SetBankId(item->ShortID);
					modified = true;
				}
				if (!item->GUID.empty() && existing->GetBankGuid() != item->GUID)
				{
					existing->SetBankGuid(item->GUID);
					modified = true;
				}
				if (existing->GetBankPath() != resolvedBankPath)
				{
					existing->SetBankPath(resolvedBankPath);
					modified = true;
				}
				if (existing->IsInitBank() != isInitBank)
				{
					existing->SetIsInitBank(isInitBank);
					modified = true;
				}
				if (modified)
				{
					existing->MarkModified();
					AssetRegistry::SaveAsset(existing);
				}
				return existing;
			}
		}

		auto asset = std::make_shared<WwiseSoundBankAsset>();
		asset->SetBankName(item->Name);
		asset->SetBankId(item->ShortID);
		asset->SetBankGuid(item->GUID);
		asset->SetBankPath(resolvedBankPath);
		asset->SetIsInitBank(isInitBank);

		JsonSerializer serializer;
		std::string content;
		if (!serializer.Serialize(asset->GetProperties(), content))
		{
			CoreLogger::Error("WwiseAssetSync: Failed to serialize WwiseSoundBankAsset '{}'.", item->Name);
			return nullptr;
		}

		std::ofstream outFile(filePath, std::ios::binary | std::ios::trunc);
		if (!outFile.is_open())
		{
			CoreLogger::Error("WwiseAssetSync: Failed to write '{}'.", filePath.string());
			return nullptr;
		}
		outFile.write(content.data(), static_cast<std::streamsize>(content.size()));
		outFile.close();

		AssetRegistry::RegisterAssetOnDisk(asset, filePath);
		asset->MarkSaved();
		return asset;
	}

	void WwiseAssetSync::SyncAll(const WwiseItemPtr& mergedRoot, const WwiseItemPtr& projectDbRoot)
	{
		std::size_t createdEvents = 0;
		std::size_t createdBanks = 0;

		SyncTreeRecursive(mergedRoot, createdEvents, createdBanks);
		SyncTreeRecursive(projectDbRoot, createdEvents, createdBanks);

		if (createdEvents > 0 || createdBanks > 0)
		{
			CoreLogger::Info("WwiseAssetSync: Generated {} SoundBank asset(s) and {} Event asset(s).", createdBanks, createdEvents);
		}
	}

	bool WwiseAssetSync::NeedsSync(const WwiseItemPtr& mergedRoot, const WwiseItemPtr& projectDbRoot)
	{
		return TreeNeedsSyncRecursive(mergedRoot) || TreeNeedsSyncRecursive(projectDbRoot);
	}

	std::uint64_t WwiseAssetSync::ComputeSoundBanksFingerprint(const fs::path& soundBanksDir)
	{
		std::error_code ec;
		if (!fs::is_directory(soundBanksDir, ec))
		{
			return 0;
		}

		std::uint64_t fingerprint = 14695981039346656037ULL;
		for (const auto& entry : fs::recursive_directory_iterator(soundBanksDir, ec))
		{
			if (ec || !entry.is_regular_file(ec))
			{
				continue;
			}

			const auto ext = entry.path().extension().string();
			if (ext != ".json" && ext != ".bnk")
			{
				continue;
			}

			const auto rel = entry.path().lexically_relative(soundBanksDir).generic_string();
			const auto size = entry.file_size(ec);
			const auto mtime = entry.last_write_time(ec).time_since_epoch().count();

			HashCombine(fingerprint, HashString(rel));
			HashCombine(fingerprint, static_cast<std::uint64_t>(size));
			HashCombine(fingerprint, static_cast<std::uint64_t>(mtime));
		}
		return fingerprint;
	}
}

#endif // EE_EDITOR_BUILD
