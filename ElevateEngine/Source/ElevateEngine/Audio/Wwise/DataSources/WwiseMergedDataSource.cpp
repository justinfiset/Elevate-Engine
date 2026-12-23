
#ifdef EE_USES_WWISE

#include "WwiseMergedDataSource.h"

#include <algorithm>
#include <cctype>

import Elevate.Foundations.CoreLogger;

namespace
{
	std::string NormalizeGuid(std::string guid)
	{
		guid.erase(std::remove_if(guid.begin(), guid.end(), [](unsigned char c) { return c == '{' || c == '}'; }), guid.end());
		std::transform(guid.begin(), guid.end(), guid.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
		return guid;
	}
}

namespace Elevate
{
	WwiseMergedDataSource::WwiseMergedDataSource(std::string& wwiseProjectPath, std::string& rootOutputPath, std::string& platform)
	{
		m_fileDataSource.reset(new WwiseFileDataSource(wwiseProjectPath));
		m_projectDataSource.reset(new WwiseProjectDBDataSource(rootOutputPath, platform));
	}

	void WwiseMergedDataSource::InitializeSource()
	{
		RefreshSource();
	}

	void WwiseMergedDataSource::RefreshSource()
	{
		m_fileDataSource->RefreshSource();
		m_projectDataSource->RefreshSource();

		// This works as the project db data source keeps all of the items at the first level in the hierarchy
		// This lets us access to the refs without having to loop over the array every time.
		std::map<std::string, WwiseItemPtr> projectDBRefs;
		if (auto dbRoot = m_projectDataSource->GetItems().lock())
		{
			for (const auto& item : dbRoot->Children)
			{
				if (item && !item->GUID.empty())
				{
					projectDBRefs.emplace(NormalizeGuid(item->GUID), item);
				}
			}
		}

		if (auto fileRoot = m_fileDataSource->GetItems().lock())
		{
			ProcessChildrenMerge(fileRoot, projectDBRefs);
		}

		// todo go get the remaining items in the refs and add them to the project
		CoreLogger::Trace("Completed the Wwise Merged Data Source Refresh.");
	}

	std::weak_ptr<WwiseItem> WwiseMergedDataSource::GetItems() const
	{
		// we return this root as this is the map that is modified, for the moment there is not copy whatsoever
		return m_fileDataSource->GetItems();
	}

	void WwiseMergedDataSource::ProcessChildrenMerge(WwiseItemPtr parent, std::map<std::string, WwiseItemPtr>& projectDBRefs)
	{
		if (!parent)
		{
			return;
		}

		for (const auto& item : parent->Children)
		{
			if (!item)
			{
				continue;
			}

			const std::string normalizedGuid = NormalizeGuid(item->GUID);
			auto it = projectDBRefs.find(normalizedGuid);
			if (it != projectDBRefs.end())
			{
				WwiseItemPtr projectDBItemRef = it->second;
				item->ShortID = projectDBItemRef->ShortID;
				item->Path = projectDBItemRef->Path;
				item->IsInBank = true;
				if (item->Type == WwiseType::SoundBank && projectDBItemRef->Type == WwiseType::SoundBank)
				{
					if (auto dstBank = std::dynamic_pointer_cast<WwiseSoundbank>(item))
					{
						if (auto srcBank = std::dynamic_pointer_cast<WwiseSoundbank>(projectDBItemRef))
						{
							dstBank->IsInitBank = srcBank->IsInitBank;
							dstBank->IsUserBank = srcBank->IsUserBank;
							dstBank->IsValid = srcBank->IsValid;
							dstBank->Language = srcBank->Language;
							dstBank->ObjectPath = srcBank->ObjectPath;
						}
					}
				}
				projectDBRefs.erase(it);
			}
			ProcessChildrenMerge(item, projectDBRefs);
		}
	}
}

#endif // #ifdef EE_USES_WWISE