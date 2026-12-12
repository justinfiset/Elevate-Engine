module;

#include <string>
#include <variant>
#include <typeindex>
#include <type_traits>

#include <glm/vec4.hpp>

export module Elevate.Core.Reflection.ReflectionTags;

import Elevate.Core.Assets.AssetMetadata;

export namespace Elevate
{
	struct EmptyTag
	{
	};

	// clang-format off
#ifdef EE_EDITOR_BUILD
#define EE_EditorTag(x) x
#else
#define EE_EditorTag(x) ::Elevate::EmptyTag{}
#endif
	// clang-format on

	// Assets tags

	struct AssetTag
	{
		AssetMetadata Meta;
		AssetTag(const AssetMetadata& meta);
	};
	struct CreateAssetMenuTag
	{
		const char* Path;
		const char* Ext;
	};
	struct AssetColorTag
	{
		float r, g, b;
	};
	using AssetOption = std::variant<CreateAssetMenuTag, AssetColorTag>;

	template <typename T, typename... Args>
	inline AssetMetadata BuildAssetMetadata(const std::string& name, const std::string& ext, Args&&... args)
	{
		AssetMetadata meta;
		meta.TypeName = name;
		meta.Extension = ext;
		meta.TypeIndex = typeid(T);

		auto processTag = [&meta](const auto& tag)
		{
			using Tag = std::decay_t<decltype(tag)>;
			if constexpr (std::is_same_v<Tag, CreateAssetMenuTag>)
			{
				meta.Flags |= AssetFlags::CreateAssetMenu;
			}
			else if constexpr (std::is_same_v<Tag, AssetColorTag>)
			{
				meta.AssetColor = glm::vec4(tag.r, tag.g, tag.b, 1.0f);
			}
		};
		(..., processTag(args));

		return meta;
	}

	// Editor Analyser Tags

	struct HideInInspectorTag
	{
	};
	struct FlattenTag
	{
	};
	struct DisplayNameTag
	{
		const char* value;
	};
	struct TooltipTag
	{
		const char* text;
	};
	struct ReadOnlyTag
	{
	};
	struct ColorTag
	{
	};
	struct EditorIconTag
	{
		const char* Path;
	};

	struct NoSerializeTag
	{
	};

	using FieldOption = std::variant<EmptyTag, // To allow empty types depending on compilation settings
		AssetTag,							   // Allow specification for assets
		// Analyser Panel
		HideInInspectorTag, EditorIconTag, FlattenTag, DisplayNameTag, TooltipTag, ReadOnlyTag, ColorTag,
		// Serialization
		NoSerializeTag>;
}