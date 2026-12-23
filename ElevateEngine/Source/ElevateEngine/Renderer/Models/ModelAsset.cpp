module;

#include <memory>
#include <string>
#include <typeinfo>

module Elevate.Renderer.Models.ModelAsset;

import Elevate.Core.Assets.AssetRegistry;
import Elevate.Foundations.CoreLogger;
import Elevate.Renderer.Models.ModelImportSettings;
import Elevate.Renderer.Models.ModelImporter;
import Elevate.Renderer.Models.ModelResource;
import Elevate.Serialization.PropertyField;

namespace Elevate
{
	namespace
	{
		// Registers the source extensions that produce a ModelAsset. This is the
		// extensible extension -> asset type mapping used by the registry scan.
		struct ModelSourceTypeRegistration
		{
			ModelSourceTypeRegistration()
			{
				// Ensure the reflected type/factory is registered. The reflection
				// statics live in the ModelAsset module interface; referencing them
				// from this implementation TU forces their instantiation so the
				// AssetRegistry can construct ModelAsset instances at load time.
				ModelAsset::EnsureTypeRegistration();

				constexpr const char* SidecarExtension = ".eemodel";

				for (const char* extension : {".glb", ".gltf", ".fbx", ".obj"})
				{
					AssetRegistry::RegisterSourceAssetType(extension, "Model", typeid(ModelAsset), SidecarExtension);
				}
			}
		} g_modelSourceTypeRegistration;
	}

	std::shared_ptr<const ModelResource> ModelAsset::GetResource() const
	{
		// Inspector edits write into m_settings without calling SetImportSettings,
		// so detect them here and drop the cached resource (and the failure latch)
		// to force a reimport with the new options.
		if (m_hasImportedSettings && !(m_importedSettings == m_settings))
		{
			m_resource.reset();
			m_importFailed = false;
			m_hasImportedSettings = false;
		}

		if (m_resource)
		{
			return m_resource;
		}

		if (m_importFailed)
		{
			return nullptr;
		}

		if (GetSourcePath().empty())
		{
			CoreLogger::Error("ModelAsset '{}' has no source file.", GetName());
			m_importFailed = true;
			return nullptr;
		}

		std::shared_ptr<ModelResource> imported = ModelImporter::Import(GetSourcePath(), m_settings);
		m_importedSettings = m_settings;
		m_hasImportedSettings = true;

		if (!imported)
		{
			m_importFailed = true;
			return nullptr;
		}

		m_resource = std::move(imported);
		return m_resource;
	}

	void ModelAsset::SetImportSettings(const ModelImportSettings& settings)
	{
		m_settings = settings;
		InvalidateResource();
		MarkModified();
	}

	void ModelAsset::InvalidateResource()
	{
		m_resource.reset();
		m_importFailed = false;
		m_hasImportedSettings = false;
	}

	PropertySet ModelAsset::GetSidecarSettings() const
	{
		return m_settings.GetProperties();
	}

	void ModelAsset::SetSidecarSettings(const PropertySet& settings)
	{
		m_settings.SetFromProperties(settings);
		InvalidateResource();
	}
}
