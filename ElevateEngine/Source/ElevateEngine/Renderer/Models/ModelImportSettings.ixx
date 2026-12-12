module;

#include "Reflection.h"

export module Elevate.Renderer.Models.ModelImportSettings;

import Elevate.Core.Types.TypeLayout;
import Elevate.Core.Types.TypeRegistry;
import Elevate.Serialization.ISerializer;
import Elevate.Serialization.PropertyField;

export namespace Elevate
{
	/// Options stored in a model's .eemodel sidecar. Defaults match the
	/// historical Assimp configuration used by the Model component.
	struct ModelImportSettings
	{
		BEGIN_STRUCT(ModelImportSettings);

		bool GenerateNormals = true;
		PROPERTY(GenerateNormals);

		bool GenerateTangents = true;
		PROPERTY(GenerateTangents);

		bool ImportMaterials = true;
		PROPERTY(ImportMaterials);

		bool ImportTextures = true;
		PROPERTY(ImportTextures);

		float Scale = 1.0f;
		PROPERTY(Scale);

		END_STRUCT();

		bool operator==(const ModelImportSettings&) const = default;
	};
}
