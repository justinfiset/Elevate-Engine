module;

#include "Reflection.h"

#include <cstdint>
#include <string>

export module Elevate.Audio.Wwise.WwiseSoundBankAsset;

import Elevate.Core.Assets.Asset;

export namespace Elevate
{
	class WwiseSoundBankAsset : public Asset
	{
		BEGIN_OBJECT(WwiseSoundBankAsset, EE_Asset("Wwise SoundBank", ".wwbank", EE_CreateAssetMenu, EE_AssetColor(0.85f, 0.55f, 0.20f)));

	public:
		const std::string& GetBankName() const
		{
			return m_bankName;
		}
		void SetBankName(const std::string& name)
		{
			m_bankName = name;
		}

		uint32_t GetBankId() const
		{
			return static_cast<uint32_t>(m_bankId);
		}
		void SetBankId(uint32_t id)
		{
			m_bankId = static_cast<int>(id);
		}

		const std::string& GetBankGuid() const
		{
			return m_bankGuid;
		}
		void SetBankGuid(const std::string& guid)
		{
			m_bankGuid = guid;
		}

		const std::string& GetBankPath() const
		{
			return m_bankPath;
		}
		void SetBankPath(const std::string& path)
		{
			m_bankPath = path;
		}

		bool IsInitBank() const
		{
			return m_isInitBank;
		}
		void SetIsInitBank(bool isInit)
		{
			m_isInitBank = isInit;
		}

		bool IsValid() const
		{
			return m_bankId != 0 || !m_bankName.empty();
		}

	private:
		// Wwise SoundBank name (e.g. "Global", "Init").
		std::string m_bankName = "";
		PROPERTY(m_bankName);

		// Wwise SoundBank ShortID.
		int m_bankId = 0;
		PROPERTY(m_bankId);

		// Wwise SoundBank GUID.
		std::string m_bankGuid = "";
		PROPERTY(m_bankGuid);

		// Relative bank file path (e.g. "Global.bnk").
		std::string m_bankPath = "";
		PROPERTY(m_bankPath);

		bool m_isInitBank = false;
		PROPERTY(m_isInitBank);

		END_OBJECT_CUSTOM();
		DECLARE_AUTO_OBJECT_LAYOUT();
	};
}
