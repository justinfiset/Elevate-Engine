module;

#include <filesystem>
#include <memory>

export module Elevate.Renderer.Models.ModelImporter;

import Elevate.Renderer.Models.ModelImportSettings;
import Elevate.Renderer.Models.ModelResource;

export namespace Elevate
{
	class ModelImporter
	{
	public:
		/// Imports a model source file using engine-owned settings. Returns
		/// nullptr and logs an error when the source cannot be imported.
		static std::shared_ptr<ModelResource> Import(const std::filesystem::path& sourcePath, const ModelImportSettings& settings);
	};
}
