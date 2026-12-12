module;

#include <memory>
#include <string>

export module Elevate.Renderer.Scene.Environment;

// Foundations
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Guid;
import Elevate.Foundations.Paths;
// Core
import Elevate.Core.Assets.AssetRegistry;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Scene;
// Renderer
import Elevate.Renderer.Cubemap;
import Elevate.Renderer.Skybox;

export namespace Elevate
{
	struct SceneEnvironment
	{
		EEObjectPtr<Skybox> skybox;
		std::shared_ptr<Cubemap> cubemap;
		std::string skyboxPath;

		void SetSkybox(const std::string& virtualPath)
		{
			if (virtualPath.empty())
			{
				ClearSkybox();
				return;
			}

			const std::string normalizedPath = PathResolver::ToVirtualPath(virtualPath);
			auto loadedSkybox = Skybox::CreateFromFile(normalizedPath);
			if (!loadedSkybox)
			{
				CoreLogger::Warn("SceneEnvironment::SetSkybox: failed to load skybox '{}'.", normalizedPath);
				return;
			}

			SetSkybox(loadedSkybox);
			if (skyboxPath.empty())
			{
				skyboxPath = normalizedPath;
			}
		}

		void SetSkybox(const std::shared_ptr<Skybox>& newSkybox)
		{
			skybox = newSkybox;
			cubemap = newSkybox ? newSkybox->GetCubemap() : nullptr;
			skyboxPath = newSkybox ? newSkybox->GetVirtualPath() : std::string{};
		}

		void SetSkybox(const Guid& skyboxGuid)
		{
			if (!skyboxGuid.IsValid())
			{
				ClearSkybox();
				return;
			}

			auto loadedSkybox = AssetRegistry::GetAsset<Skybox>(skyboxGuid);
			if (!loadedSkybox)
			{
				CoreLogger::Warn("SceneEnvironment::SetSkybox: failed to resolve skybox guid '{}'.", skyboxGuid.ToString());
				return;
			}

			SetSkybox(loadedSkybox);
		}

		void ClearSkybox()
		{
			skybox.reset();
			cubemap.reset();
			skyboxPath.clear();
		}

		void SetCubemap(const std::string& cubemapFilePath)
		{
			SetSkybox(cubemapFilePath);
		}

		const Cubemap* GetCubemap() const
		{
			if (skybox && skybox->GetCubemap())
			{
				return skybox->GetCubemap().get();
			}
			return cubemap.get();
		}

		const std::string& GetSkyboxPath() const
		{
			return skyboxPath;
		}
	};
}

export namespace Elevate
{
	SceneEnvironment* GetSceneEnvironment(Scene* scene)
	{
		if (!scene)
		{
			CoreLogger::Warn("GetSceneEnvironment: Scene is null.");
			return nullptr;
		}

		return scene->TryGetContext<SceneEnvironment>();
	}
}
