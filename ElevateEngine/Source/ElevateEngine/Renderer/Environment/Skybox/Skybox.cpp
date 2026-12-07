module;

#include <filesystem>
#include <memory>
#include <string>

#include <rapidjson/document.h>

module Elevate.Renderer.Skybox;

// Foundations
import Elevate.Foundations.Bytes;
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Files;
import Elevate.Foundations.Guid;
import Elevate.Foundations.Paths;
// Core
import Elevate.Core.Assets.AssetRegistry;
// Serialization
import Elevate.Serialization.JsonSerializer;
import Elevate.Serialization.PropertyField;

namespace fs = std::filesystem;

namespace Elevate
{
	void Skybox::OnLoad()
	{
		if (m_virtualPath.empty())
		{
			if (const AssetEntry* entry = AssetRegistry::GetEntry(GetGuid()))
			{
				if (entry->isOnDisk && !entry->FilePath.empty())
				{
					m_virtualPath = PathResolver::ToVirtualPath(entry->FilePath);
				}
			}
		}

		Load();
	}

	bool Skybox::IsComplete() const
	{
		return !m_right.empty() && !m_left.empty() && !m_up.empty() && !m_down.empty() && !m_front.empty() && !m_back.empty();
	}

	bool Skybox::Load()
	{
		if (!IsComplete())
		{
			return false;
		}

		m_right = PathResolver::ToVirtualPath(m_right);
		m_left = PathResolver::ToVirtualPath(m_left);
		m_up = PathResolver::ToVirtualPath(m_up);
		m_down = PathResolver::ToVirtualPath(m_down);
		m_front = PathResolver::ToVirtualPath(m_front);
		m_back = PathResolver::ToVirtualPath(m_back);

		std::string resolvedPaths[6] = {
			PathResolver::Resolve(m_right).string(),
			PathResolver::Resolve(m_left).string(),
			PathResolver::Resolve(m_up).string(),
			PathResolver::Resolve(m_down).string(),
			PathResolver::Resolve(m_front).string(),
			PathResolver::Resolve(m_back).string(),
		};

		const std::string sourcePath = GetVirtualPath();
		m_cubemap = std::make_shared<Cubemap>(resolvedPaths, sourcePath);
		return m_cubemap && m_cubemap->GetTextureID() != 0;
	}

	std::shared_ptr<Skybox> Skybox::CreateFromFile(const std::string& virtualPath)
	{
		if (virtualPath.empty())
		{
			return nullptr;
		}

		const std::string normalizedVirtualPath = PathResolver::ToVirtualPath(virtualPath);
		const fs::path resolvedPath = PathResolver::Resolve(normalizedVirtualPath);

		if (AssetRegistry::IsPathRegistered(resolvedPath))
		{
			const Guid guid = AssetRegistry::GetPathGuid(resolvedPath);
			if (auto existing = AssetRegistry::GetAsset<Skybox>(guid))
			{
				if (existing->GetVirtualPath().empty())
				{
					existing->SetVirtualPath(normalizedVirtualPath);
				}
				return existing;
			}
		}

		const std::string content = Files::GetFileContent(resolvedPath.string());
		if (content.empty())
		{
			CoreLogger::Error("Skybox::CreateFromFile: failed to read '{}'.", normalizedVirtualPath);
			return nullptr;
		}

		auto skybox = std::make_shared<Skybox>();
		skybox->SetVirtualPath(normalizedVirtualPath);

		JsonSerializer serializer;
		PropertySet props;
		if (serializer.Deserialize(ByteUtils::FromString(content), props) && !props.empty())
		{
			skybox->SetFromProperties(props);
		}

		// Legacy .sky files used unprefixed face keys ("right", "left", ...).
		if (!skybox->IsComplete())
		{
			rapidjson::Document doc;
			doc.Parse(content.c_str());
			if (!doc.HasParseError() && doc.IsObject())
			{
				auto readFace = [&doc](const char* key) -> std::string
				{
					auto it = doc.FindMember(key);
					if (it != doc.MemberEnd() && it->value.IsString())
					{
						return it->value.GetString();
					}
					return {};
				};

				skybox->SetFaces(readFace("right"), readFace("left"), readFace("up"), readFace("down"), readFace("front"), readFace("back"));
			}
		}

		skybox->OnLoad();
		return skybox;
	}

	std::string Skybox::GetVirtualPath() const
	{
		if (!m_virtualPath.empty())
		{
			return m_virtualPath;
		}

		if (const AssetEntry* entry = AssetRegistry::GetEntry(GetGuid()))
		{
			if (entry->isOnDisk && !entry->FilePath.empty())
			{
				return PathResolver::ToVirtualPath(entry->FilePath);
			}
		}

		return {};
	}

	void Skybox::SetVirtualPath(const std::string& virtualPath)
	{
		m_virtualPath = PathResolver::ToVirtualPath(virtualPath);
	}

	void Skybox::SetRight(const std::string& path)
	{
		m_right = PathResolver::ToVirtualPath(path);
		MarkModified();
	}

	void Skybox::SetLeft(const std::string& path)
	{
		m_left = PathResolver::ToVirtualPath(path);
		MarkModified();
	}

	void Skybox::SetUp(const std::string& path)
	{
		m_up = PathResolver::ToVirtualPath(path);
		MarkModified();
	}

	void Skybox::SetDown(const std::string& path)
	{
		m_down = PathResolver::ToVirtualPath(path);
		MarkModified();
	}

	void Skybox::SetFront(const std::string& path)
	{
		m_front = PathResolver::ToVirtualPath(path);
		MarkModified();
	}

	void Skybox::SetBack(const std::string& path)
	{
		m_back = PathResolver::ToVirtualPath(path);
		MarkModified();
	}

	void Skybox::SetFaces(
		const std::string& right, const std::string& left, const std::string& up, const std::string& down, const std::string& front, const std::string& back)
	{
		m_right = PathResolver::ToVirtualPath(right);
		m_left = PathResolver::ToVirtualPath(left);
		m_up = PathResolver::ToVirtualPath(up);
		m_down = PathResolver::ToVirtualPath(down);
		m_front = PathResolver::ToVirtualPath(front);
		m_back = PathResolver::ToVirtualPath(back);
		MarkModified();
	}
}
