module;

#include <memory>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <cstring>
#include <cctype>
#include <tuple>
#include <utility>
#include <variant>

module Elevate.Renderer.Materials.Material;

import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Data;
import Elevate.Foundations.Guid;

import Elevate.Core.Assets.AssetRegistry;
import Elevate.Core.Types.TypeField;
import Elevate.Core.Types.TypeLayout;
import Elevate.Core.Types.TypeRegistry;

import Elevate.Renderer.Texture;
import Elevate.Renderer.Shaders;
import Elevate.Serialization.PropertyField;

namespace Elevate
{
	Material::ShaderBinder Material::s_shaderBinder = nullptr;
	Material::TextureBinder Material::s_textureBinder = nullptr;

	void Material::SetRendererBindings(ShaderBinder shaderBinder, TextureBinder textureBinder)
	{
		s_shaderBinder = shaderBinder;
		s_textureBinder = textureBinder;
	}

	MaterialID Material::s_nextId = EE_FIRST_MATERIAL_ID;

	Material::Material() : m_id(s_nextId++)
	{
		// Use the default shader asset and resolve it when used
		m_shaderAsset.SetGuid(EE_DEFAULT_SHADER_GUID);
	}

	Material::Material(const std::shared_ptr<Shader>& shader) : Material()
	{
		m_shader = shader;
		m_hasExplicitShader = true;

		BuildUniformStorage();
	}

	void Material::SetFromProperties(const PropertySet& props)
	{
		// Resolve the shader asset before building the layout so the material's
		// uniforms are part of the properties that can be restored from disk.
		for (const PropertyField& prop : props)
		{
			if (prop.Name != "m_shaderAsset")
				continue;

			if (const auto* guid = std::get_if<std::string>(&prop.Value); guid && !guid->empty())
			{
				m_shaderAsset.SetGuid(Guid::FromString(*guid));
				ResolveShader();
			}
			break;
		}

		// GetLayout() only exposes uniforms that were explicitly set. Mark the
		// ones present in the saved properties as defined so the layout can
		// restore them instead of silently dropping them on load.
		if (m_shader)
		{
			const auto& uniforms = m_shader->GetLayout();
			for (const auto& uniform : uniforms)
			{
				if (uniform.Index >= m_definedUniforms.size())
					continue;

				const auto it = std::find_if(props.begin(), props.end(), [&uniform](const PropertyField& prop) { return prop.Name == uniform.Name; });
				if (it != props.end())
				{
					m_definedUniforms[uniform.Index] = true;
				}
			}
		}

		EEObject::SetFromProperties(props);
	}

	TypeLayout Material::GetLayout() const
	{
		ResolveShader();

		std::vector<TypeField> allFields;

		TypeField guidField("m_guid", EngineDataType::GUID, GetGuidOffset());
		guidField.data = reinterpret_cast<const char*>(this) + GetGuidOffset();
		allFields.push_back(guidField);

		const size_t shaderAssetOffset = reinterpret_cast<const char*>(&m_shaderAsset) - reinterpret_cast<const char*>(this);
		TypeField shaderAssetField("m_shaderAsset", EngineDataType::ObjectPtr, shaderAssetOffset, "ShaderAsset");
		shaderAssetField.targetTypeKey = TypeRegistry::GetTypeKey<ShaderAsset>();
		shaderAssetField.data = reinterpret_cast<const char*>(this) + shaderAssetOffset;

		allFields.push_back(shaderAssetField);

		if (m_shader && m_shaderAsset)
		{
			const auto& layout = m_shader->GetLayout();

			for (const auto& uniform : layout)
			{
				if (uniform.Type == ShaderDataType::Sampler2D)
				{
					continue;
				}

				if (uniform.Name == ShaderUniforms::ViewProj || uniform.Name == ShaderUniforms::CamPos || uniform.Name == ShaderUniforms::Model)
				{
					continue;
				}

				TypeField field(uniform.Name, uniform.Type, m_buffer.data() + uniform.Offset);
				field.isColor = true; // We can't make the diff between vectors and colors.
				field.onChanged = [this, index = uniform.Index]()
				{
					if (index < m_definedUniforms.size())
					{
						m_definedUniforms[index] = true;
					}
				};

				allFields.push_back(field);
			}
		}

		return TypeLayout(this, GetName(), allFields);
	}

	void Material::SetTexture(const std::string& name, std::shared_ptr<Texture> texture)
	{
		m_textures[name] = std::move(texture);
	}

	std::shared_ptr<Texture> Material::GetTextureForUniform(const std::string& uniformName) const
	{
		if (m_textures.empty())
		{
			return nullptr;
		}

		auto it = m_textures.find(uniformName);
		if (it != m_textures.end())
		{
			return it->second;
		}

		static auto containsCaseless = [](std::string_view str, std::string_view sub)
		{ return std::search(str.begin(), str.end(), sub.begin(), sub.end(), [](char a, char b) { return ::tolower(a) == ::tolower(b); }) != str.end(); };

		static constexpr std::string_view keywords[] = {"diffuse", "specular", "ambient", "normal"};

		for (const auto& [key, tex] : m_textures)
		{
			for (auto kw : keywords)
			{
				if (containsCaseless(uniformName, kw) && containsCaseless(key, kw))
					return tex;
			}
		}

		return nullptr;
	}

	void Material::Apply()
	{
		ResolveShader();

		if (!m_shader)
		{
			return;
		}

		if (s_shaderBinder)
		{
			s_shaderBinder(m_shader);
		}

		m_shader->SetUniform1i("useMaterialValues", 0);

		const auto& layout = m_shader->GetLayout();

		for (const auto& uniform : layout)
		{
			if (uniform.Type == ShaderDataType::Sampler2D)
				continue;

			if (uniform.Name == ShaderUniforms::ViewProj || uniform.Name == ShaderUniforms::CamPos || uniform.Name == ShaderUniforms::Model)
			{
				continue;
			}

			if (m_definedUniforms[uniform.Index])
			{
				m_shader->SetUniform(uniform.Name, uniform.Type, m_buffer.data() + uniform.Offset);
			}
		}

		uint32_t slot = 0;
		std::string hasFlagName;
		hasFlagName.reserve(64);

		for (const auto& uniform : layout)
		{
			if (uniform.Type != ShaderDataType::Sampler2D)
				continue;

			const std::string& texName = uniform.Name;
			std::shared_ptr<Texture> texture = GetTextureForUniform(texName);

			hasFlagName.assign("has_").append(texName);

			if (texture && texture->IsTextureLoaded() && texture->GetWidth() > 0 && texture->GetHeight() > 0)
			{
				if (s_textureBinder)
				{
					s_textureBinder(texture, static_cast<uint8_t>(slot));
				}
				m_shader->SetUniform1i(texName, slot);
				m_shader->SetUniform1i(hasFlagName, 1);
			}
			else
			{
				if (s_textureBinder)
				{
					s_textureBinder(TextureManager::GetDefaultTexture(), static_cast<uint8_t>(slot));
				}
				m_shader->SetUniform1i(texName, slot);
				m_shader->SetUniform1i(hasFlagName, 0);
			}

			slot++;
		}
	}

	std::shared_ptr<Shader> Material::GetShader() const
	{
		ResolveShader();
		return m_shader;
	}

	namespace
	{
		// Runtime materials need stable GUIDs so saved scene references still
		// resolve after reopening the scene or restarting the editor.
		Guid MakeRuntimeMaterialGuid(MaterialID id)
		{
			std::ostringstream out;
			out << "e0000000-0000-0000-0000-" << std::hex << std::setw(12) << std::setfill('0') << id;
			return Guid::FromString(out.str());
		}
	}

	MaterialPtr MaterialFactory::Create(const std::shared_ptr<Shader>& shader)
	{
		if (!shader)
			return nullptr;

		// Build the stable EEObjectPtr only after registration so the pointer's
		// cached GUID matches the material's real GUID. Previously the pointer
		// kept the random constructor GUID, so scenes serialized that stale value.
		std::shared_ptr<Material> material(new Material(shader));
		const Guid legacyGuid = material->GetGuid();
		const Guid stableGuid = MakeRuntimeMaterialGuid(material->GetID());

		material->SetGuid(stableGuid);
		AssetRegistry::RegisterAsset(std::static_pointer_cast<Asset>(material));

		// Scenes saved before stable runtime material GUIDs used the random
		// constructor GUID. Keep those references resolvable in this session;
		// once the scene is re-saved it will contain the stable GUID.
		AssetRegistry::RegisterAssetAlias(legacyGuid, stableGuid);

		return MaterialPtr(material);
	}

	MaterialPtr MaterialRegistry::LoadMaterial(const std::shared_ptr<Shader>& shader)
	{
		if (!shader)
			return nullptr;
		MaterialPtr material = MaterialFactory::Create(shader);
		instance().m_materials[material->GetID()] = material;
		return material;
	}

	MaterialPtr MaterialRegistry::GetMaterial(MaterialID id)
	{
		auto& materials = instance().m_materials;
		auto it = materials.find(id);
		return (it != materials.end()) ? it->second : nullptr;
	}

	void MaterialRegistry::_Init()
	{
		m_materials[EE_DEFAULT_MATERIAL] = MaterialFactory::Create(ShaderManager::GetShader(EE_DEFAULT_SHADER));
		m_materials[EE_ERROR_MATERIAL] = MaterialFactory::Create(ShaderManager::GetShader(EE_ERROR_SHADER));
		CoreLogger::Info("Initialized MaterialRegistry.");
	}

	MaterialRegistry& MaterialRegistry::instance()
	{
		static MaterialRegistry inst;
		return inst;
	}
}