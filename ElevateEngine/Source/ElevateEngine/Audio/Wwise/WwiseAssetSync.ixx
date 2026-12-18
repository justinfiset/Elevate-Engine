module;

#ifdef EE_EDITOR_BUILD

#include <cstdint>
#include <filesystem>
#include <memory>

#include <ElevateEngine/Audio/Wwise/WwiseItem.h>

#endif // EE_EDITOR_BUILD

export module Elevate.Audio.Wwise.AssetSync;

#ifdef EE_EDITOR_BUILD

import Elevate.Audio.Wwise.WwiseEventAsset;
import Elevate.Audio.Wwise.WwiseSoundBankAsset;

export namespace Elevate
{
	class WwiseAssetSync
	{
	public:
		static std::shared_ptr<WwiseEventAsset> EnsureEventAsset(const WwiseItemPtr& item);
		static std::shared_ptr<WwiseSoundBankAsset> EnsureSoundBankAsset(const WwiseItemPtr& item);

		static void SyncAll(const WwiseItemPtr& mergedRoot, const WwiseItemPtr& projectDbRoot = nullptr);
		static bool NeedsSync(const WwiseItemPtr& mergedRoot, const WwiseItemPtr& projectDbRoot = nullptr);
		static std::uint64_t ComputeSoundBanksFingerprint(const std::filesystem::path& soundBanksDir);
	};
}

#endif // EE_EDITOR_BUILD
