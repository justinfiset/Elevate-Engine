module;

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>

module Elevate.Core.Assets.AssetSidecar;

import Elevate.Foundations.Bytes;
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Data;
import Elevate.Foundations.Files;
import Elevate.Foundations.Guid;
import Elevate.Serialization.JsonSerializer;
import Elevate.Serialization.PropertyField;

namespace fs = std::filesystem;

namespace Elevate
{
	namespace
	{
		const PropertyField* FindField(const PropertySet& fields, std::string_view name)
		{
			for (const PropertyField& field : fields)
			{
				if (field.Name == name)
				{
					return &field;
				}
			}

			return nullptr;
		}

		void SetError(std::string* error, std::string message)
		{
			if (error)
			{
				*error = std::move(message);
			}
		}

		PropertyField MakeField(std::string name, EngineDataType type, PropertyValue value)
		{
			PropertyField field;
			field.Name = std::move(name);
			field.Path = field.Name;
			field.Type = type;
			field.Value = std::move(value);
			return field;
		}

		// Deserialized JSON fields carry paths rooted at the envelope key
		// ("settings/GenerateNormals"). Settings are applied to a standalone
		// reflected object, so rebase them to their own root.
		void RebaseFieldPaths(PropertySet& fields, const std::string& parentPath)
		{
			for (PropertyField& field : fields)
			{
				field.Path = parentPath.empty() ? field.Name : parentPath + "/" + field.Name;
				field.Depth = parentPath.empty() ? 0 : static_cast<uint16_t>(std::count(field.Path.begin(), field.Path.end(), '/') + 1);

				if (auto* container = std::get_if<PropertyContainer>(&field.Value))
				{
					RebaseFieldPaths(container->Children, field.Path);
				}
			}
		}
	}

	fs::path AssetSidecar::GetSidecarPath(const fs::path& sourcePath, const std::string& sidecarExtension)
	{
		fs::path sidecarPath = sourcePath;
		sidecarPath.replace_extension(sidecarExtension);
		return sidecarPath;
	}

	SidecarLoadResult AssetSidecar::Load(const fs::path& sidecarPath, SidecarData& out, std::string* error)
	{
		std::error_code existsError;
		if (!fs::exists(sidecarPath, existsError) || existsError)
		{
			SetError(error, "sidecar file does not exist");
			return SidecarLoadResult::Missing;
		}

		const std::string content = Files::GetFileContent(sidecarPath);
		if (content.empty())
		{
			SetError(error, "sidecar file is empty or unreadable");
			return SidecarLoadResult::Malformed;
		}

		PropertySet fields;
		JsonSerializer serializer;
		if (!serializer.Deserialize(ByteUtils::FromString(content), fields))
		{
			SetError(error, "sidecar JSON could not be parsed");
			return SidecarLoadResult::Malformed;
		}

		const PropertyField* versionField = FindField(fields, "version");
		if (!versionField)
		{
			SetError(error, "missing 'version' field");
			return SidecarLoadResult::Malformed;
		}

		const auto* version = std::get_if<int64_t>(&versionField->Value);
		if (!version || *version < 1)
		{
			SetError(error, "invalid 'version' field");
			return SidecarLoadResult::Malformed;
		}

		if (static_cast<uint64_t>(*version) != static_cast<uint64_t>(SidecarData::CurrentVersion))
		{
			SetError(error, "unsupported sidecar version " + std::to_string(*version));
			return SidecarLoadResult::UnsupportedVersion;
		}

		const PropertyField* guidField = FindField(fields, "guid");
		const auto* guidString = guidField ? std::get_if<std::string>(&guidField->Value) : nullptr;
		if (!guidString)
		{
			SetError(error, "missing or invalid 'guid' field");
			return SidecarLoadResult::Malformed;
		}

		const Guid guid = Guid::FromString(*guidString);
		if (!guid.IsValid())
		{
			SetError(error, "invalid asset guid '" + *guidString + "'");
			return SidecarLoadResult::InvalidGuid;
		}

		const PropertyField* typeField = FindField(fields, "assetType");
		const auto* typeString = typeField ? std::get_if<std::string>(&typeField->Value) : nullptr;
		if (!typeString || typeString->empty())
		{
			SetError(error, "missing or invalid 'assetType' field");
			return SidecarLoadResult::Malformed;
		}

		const PropertyField* sourceField = FindField(fields, "source");
		const auto* sourceString = sourceField ? std::get_if<std::string>(&sourceField->Value) : nullptr;

		const PropertyField* settingsField = FindField(fields, "settings");
		if (!settingsField || settingsField->Type != EngineDataType::Custom || !settingsField->IsContainer())
		{
			SetError(error, "missing or invalid 'settings' container");
			return SidecarLoadResult::Malformed;
		}

		out.Version = static_cast<uint32_t>(*version);
		out.AssetGuid = guid;
		out.AssetType = *typeString;
		out.SourcePath = sourceString ? *sourceString : std::string{};
		out.Settings = settingsField->GetChildren();
		RebaseFieldPaths(out.Settings, "");

		if (error)
		{
			error->clear();
		}
		return SidecarLoadResult::Loaded;
	}

	bool AssetSidecar::Save(const fs::path& sidecarPath, const SidecarData& data, std::string* error)
	{
		if (!data.AssetGuid.IsValid())
		{
			SetError(error, "cannot save sidecar with an invalid asset guid");
			CoreLogger::Error("AssetSidecar: refusing to save '{}' with an invalid asset guid.", sidecarPath.string());
			return false;
		}

		if (data.AssetType.empty())
		{
			SetError(error, "cannot save sidecar with an empty asset type");
			CoreLogger::Error("AssetSidecar: refusing to save '{}' with an empty asset type.", sidecarPath.string());
			return false;
		}

		PropertySet fields;
		fields.reserve(5);

		fields.push_back(MakeField("version", EngineDataType::Int, static_cast<int64_t>(SidecarData::CurrentVersion)));
		fields.push_back(MakeField("guid", EngineDataType::String, data.AssetGuid.ToString()));
		fields.push_back(MakeField("assetType", EngineDataType::String, data.AssetType));
		fields.push_back(MakeField("source", EngineDataType::String, data.SourcePath));

		PropertyContainer settingsContainer;
		settingsContainer.Children = data.Settings;
		fields.push_back(MakeField("settings", EngineDataType::Custom, std::move(settingsContainer)));

		JsonSerializer serializer;
		std::string content;
		if (!serializer.Serialize(fields, content))
		{
			SetError(error, "failed to serialize sidecar JSON");
			CoreLogger::Error("AssetSidecar: failed to serialize metadata for '{}'.", sidecarPath.string());
			return false;
		}

		std::error_code parentError;
		const fs::path parent = sidecarPath.parent_path();
		if (!parent.empty())
		{
			fs::create_directories(parent, parentError);
			if (parentError)
			{
				SetError(error, "failed to create sidecar directory: " + parentError.message());
				CoreLogger::Error("AssetSidecar: could not create directory '{}': {}", parent.string(), parentError.message());
				return false;
			}
		}

		std::ofstream outFile(sidecarPath, std::ios::binary | std::ios::trunc);
		if (!outFile.is_open())
		{
			SetError(error, "failed to open sidecar for writing");
			CoreLogger::Error("AssetSidecar: failed to open '{}' for writing.", sidecarPath.string());
			return false;
		}

		outFile.write(content.data(), static_cast<std::streamsize>(content.size()));
		outFile.flush();

		if (!outFile.good())
		{
			SetError(error, "failed to write sidecar");
			CoreLogger::Error("AssetSidecar: failed to write '{}'.", sidecarPath.string());
			return false;
		}

		outFile.close();
		if (outFile.fail())
		{
			SetError(error, "failed to close sidecar");
			CoreLogger::Error("AssetSidecar: failed to close '{}'.", sidecarPath.string());
			return false;
		}

		if (error)
		{
			error->clear();
		}
		return true;
	}
}
