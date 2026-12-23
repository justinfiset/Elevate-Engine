module;

#include <memory>
#include <string>

#include "Reflection.h"

export module Elevate.Renderer.Skybox;

// Core
import Elevate.Core.Assets.Asset;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Types.TypeLayout;
// Renderer
import Elevate.Renderer.Cubemap;

export namespace Elevate
{
	class Skybox : public Asset
	{
		BEGIN_OBJECT(Skybox, EE_Asset("Skybox", ".sky", EE_CreateAssetMenu, EE_AssetColor(0.35f, 0.65f, 0.95f)));

	public:
		Skybox() = default;
		~Skybox() override = default;

		void OnLoad() override;

		bool IsComplete() const;
		bool Load();

		static std::shared_ptr<Skybox> CreateFromFile(const std::string& virtualPath);

		const std::shared_ptr<Cubemap>& GetCubemap() const
		{
			return m_cubemap;
		}

		std::string GetVirtualPath() const;
		void SetVirtualPath(const std::string& virtualPath);

		const std::string& GetRight() const
		{
			return m_right;
		}
		const std::string& GetLeft() const
		{
			return m_left;
		}
		const std::string& GetUp() const
		{
			return m_up;
		}
		const std::string& GetDown() const
		{
			return m_down;
		}
		const std::string& GetFront() const
		{
			return m_front;
		}
		const std::string& GetBack() const
		{
			return m_back;
		}

		void SetRight(const std::string& path);
		void SetLeft(const std::string& path);
		void SetUp(const std::string& path);
		void SetDown(const std::string& path);
		void SetFront(const std::string& path);
		void SetBack(const std::string& path);

		void SetFaces(const std::string& right, const std::string& left, const std::string& up, const std::string& down, const std::string& front,
			const std::string& back);

	private:
		std::string m_right;
		PROPERTY(m_right);

		std::string m_left;
		PROPERTY(m_left);

		std::string m_up;
		PROPERTY(m_up);

		std::string m_down;
		PROPERTY(m_down);

		std::string m_front;
		PROPERTY(m_front);

		std::string m_back;
		PROPERTY(m_back);

		std::string m_virtualPath;
		std::shared_ptr<Cubemap> m_cubemap;

		END_OBJECT_CUSTOM();
		DECLARE_AUTO_OBJECT_LAYOUT();
	};

	using SkyboxPtr = EEObjectPtr<Skybox>;
}
