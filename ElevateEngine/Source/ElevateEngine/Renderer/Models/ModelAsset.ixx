module;

#include <memory>

#include "Reflection.h"

export module Elevate.Renderer.Models.ModelAsset;

import Elevate.Core.Assets.Asset;
import Elevate.Renderer.Models.ModelImportSettings;
import Elevate.Renderer.Models.ModelResource;
import Elevate.Serialization.PropertyField;

export namespace Elevate
{
	/// Asset that represents a model source file (glb/gltf/fbx/obj). The asset
	/// GUID and import settings live in a .eemodel sidecar while the source file
	/// itself is never modified.
	class ModelAsset : public Asset
	{
		BEGIN_OBJECT(ModelAsset, EE_Asset("Model", ".eemodel", EE_AssetColor(0.9f, 0.55f, 0.2f)));

	public:
		ModelAsset() = default;
		~ModelAsset() override = default;

		/// Lazily imports and caches the engine-owned model resource.
		std::shared_ptr<const ModelResource> GetResource() const;

		const ModelImportSettings& GetImportSettings() const
		{
			return m_settings;
		}

		void SetImportSettings(const ModelImportSettings& settings);
		void InvalidateResource();

		PropertySet GetSidecarSettings() const override;
		void SetSidecarSettings(const PropertySet& settings) override;

	private:
		ModelImportSettings m_settings;
		PROPERTY(m_settings);

		/// Settings used by the most recent import attempt. Comparing them with
		/// the live settings lets GetResource() notice edits made through the
		/// generic asset inspector, which writes to m_settings directly.
		mutable ModelImportSettings m_importedSettings;
		mutable bool m_hasImportedSettings = false;

		mutable std::shared_ptr<const ModelResource> m_resource;
		mutable bool m_importFailed = false;

		END_OBJECT_CUSTOM();
		DECLARE_AUTO_OBJECT_LAYOUT();
	};
}
