#pragma once

#ifdef EE_USES_WWISE

#ifndef WWISE_DB_STANDARD_TYPES
#define WWISE_DB_STANDARD_TYPES
#endif

#include <WwiseProjectDatabase/WwiseProjectDatabase.h>

#include <filesystem>
#include <string>

#include <ElevateEngine/Audio/Wwise/DataSources/WwiseDataSource.h>
#include <ElevateEngine/Audio/Wwise/WwiseItem.h>

struct WwiseCRefSoundBank;

namespace Elevate
{
	class WwiseProjectDBDataSource : public WwiseDataSource
	{
	public:
		WwiseProjectDBDataSource(const std::string& rootOutputPath, const std::string& platform) : m_rootOutputPath(rootOutputPath), m_platform(platform)
		{
		}

		~WwiseProjectDBDataSource() = default;

		virtual void InitializeSource() override
		{
			RefreshSource();
		}

		virtual void RefreshSource() override
		{
			m_treeRoot.reset(new WwiseItem());
			m_treeRoot->Type = WwiseType::TreeRoot;
			m_treeRoot->IsInBank = true;

			if (!std::filesystem::is_directory(m_rootOutputPath))
			{
				return;
			}

			Wwise_ProjectDB_Init(m_rootOutputPath.c_str(), m_platform.c_str());

			PopulateSoundbanks(); // This also populates the events

			PopulateSwitchGroups();
			PopulateSwitches();

			PopulateStateGroups();
			PopulateStates();

			PopulateGameParameters();
			PopulateBusses();
			PopulateAuxBusses();
		}

	protected:
		void PopulateSoundbanks()
		{
			uint32_t count = (uint32_t)Wwise_ProjectDB_GetSoundBankCount();
			void* arr = (void*)Wwise_ProjectDB_GetAllSoundBanksRef();
			for (uint32_t i = 0; i < count; i++)
			{
				const ::WwiseCRefSoundBank* ref = Wwise_ProjectDB_GetSoundBankRefIndex(arr, i);
				if (ref)
				{
					WwiseSoundbankPtr item = WwiseSoundbank::Create();
					item->IsInitBank = ref->bIsInitBank;
					item->IsUserBank = ref->bIsUserBank;
					item->IsValid = ref->bIsValid;
					item->GUID = ref->guid->ToString().String;
					item->ShortID = (uint32_t)ref->shortId;
					item->Language = ref->language;
					item->Name = ref->name;
					item->Path = ref->path;
					item->ObjectPath = ref->objectPath;
					m_treeRoot->AddChildren(item);
					PopulateEvents(ref);
				}
			}
			Wwise_ProjectDB_DeleteSoundBanksArrayRef(arr);
		}

		void PopulateEvents(const WwiseCRefSoundBank* bnkRef)
		{
			uint32_t count = (uint32_t)bnkRef->eventsCount;
			void* arr = (void*)bnkRef->events;
			for (uint32_t i = 0; i < count; i++)
			{
				const ::WwiseCRefEvent* ref = Wwise_ProjectDB_GetEvent(arr, i);
				if (ref)
				{
					WwiseEventPtr item = WwiseEvent::Create();
					item->GUID = ref->guid->ToString().String;
					item->MaxAttenuation = ref->maxAttenuation;
					item->MaxDuration = ref->maxDuration;
					item->MinDuration = ref->minDuration;
					item->Name = ref->name;
					item->Path = ref->path;
					item->ShortID = (uint32_t)ref->shortId;
					item->SoundbankShortId = (uint32_t)bnkRef->shortId;
					m_treeRoot->AddChildren(item);
				}
			}
		}

		void PopulateSwitchGroups()
		{
			uint32_t count = (uint32_t)Wwise_ProjectDB_GetSwitchGroupCount();
			void* arr = (void*)Wwise_ProjectDB_GetAllSwitchGroupRef();
			for (uint32_t i = 0; i < count; i++)
			{
				const WwiseCRefGroup* ref = Wwise_ProjectDB_GetStateGroup(arr, i);
				if (ref)
				{
					WwiseSwitchGroupPtr item = WwiseSwitchGroup::Create();
					item->GUID = ref->groupGuid->ToString().String;
					item->Name = ref->groupName;
					item->Path = ref->groupPath;
					item->ShortID = (uint32_t)ref->groupShortId;
					m_treeRoot->AddChildren(item);
				}
			}
			Wwise_ProjectDB_DeleteSwitchGroupArrayRef(arr);
		}

		void PopulateSwitches()
		{
			uint32_t count = (uint32_t)Wwise_ProjectDB_GetSwitchCount();
			void* arr = (void*)Wwise_ProjectDB_GetAllSwitchRef();
			for (uint32_t i = 0; i < count; i++)
			{
				const WwiseCRefSwitch* ref = Wwise_ProjectDB_GetSwitch(arr, i);
				if (ref)
				{
					WwiseSwitchPtr item = WwiseSwitch::Create();
					item->GUID = ref->switchGuid->ToString().String;
					item->Name = ref->switchName;
					item->Path = ref->switchPath;
					item->ShortID = (uint32_t)ref->switchShortId;
					item->GroupShortId = (uint32_t)ref->groupShortId;
					m_treeRoot->AddChildren(item);
				}
			}
			Wwise_ProjectDB_DeleteStateArrayRef(arr);
		}

		void PopulateStateGroups()
		{
			uint32_t count = (uint32_t)Wwise_ProjectDB_GetStateGroupCount();
			void* arr = (void*)Wwise_ProjectDB_GetAllStateGroupRef();
			for (uint32_t i = 0; i < count; i++)
			{
				const WwiseCRefGroup* ref = Wwise_ProjectDB_GetStateGroup(arr, i);
				if (ref)
				{
					WwiseStateGroupPtr item = WwiseStateGroup::Create();
					item->GUID = ref->groupGuid->ToString().String;
					item->Name = ref->groupName;
					item->Path = ref->groupPath;
					item->ShortID = (uint32_t)ref->groupShortId;
					m_treeRoot->AddChildren(item);
				}
			}
			Wwise_ProjectDB_DeleteStateGroupArrayRef(arr);
		}

		void PopulateStates()
		{
			uint32_t count = (uint32_t)Wwise_ProjectDB_GetStateCount();
			void* arr = (void*)Wwise_ProjectDB_GetAllStateRef();
			for (uint32_t i = 0; i < count; i++)
			{
				const WwiseCRefState* ref = Wwise_ProjectDB_GetState(arr, i);
				if (ref)
				{
					WwiseStatePtr item = WwiseState::Create();
					item->GUID = ref->stateGuid->ToString().String;
					item->Name = ref->stateName;
					item->Path = ref->statePath;
					item->ShortID = (uint32_t)ref->stateShortId;
					item->GroupShortId = (uint32_t)ref->groupShortId;
					m_treeRoot->AddChildren(item);
				}
			}
			Wwise_ProjectDB_DeleteStateArrayRef(arr);
		}

		void PopulateGameParameters()
		{
			uint32_t count = (uint32_t)Wwise_ProjectDB_GetGameParameterCount();
			void* arr = (void*)Wwise_ProjectDB_GetAllGameParameterRef();
			for (uint32_t i = 0; i < count; i++)
			{
				const WwiseCRefGameParameter* ref = Wwise_ProjectDB_GetGameParameter(arr, i);
				if (ref)
				{
					WwiseGameParameterPtr item = WwiseGameParameter::Create();
					item->Name = std::string(Wwise_ProjectDB_GetGameParameterName((void*)ref));
					item->Path = Wwise_ProjectDB_GetGameParameterPath((void*)ref);
					item->ShortID = (uint32_t)Wwise_ProjectDB_GetGameParameterShortId((void*)ref);
					item->GUID = Wwise_ProjectDB_GetGameParameterGuid((void*)ref)->Guid.ToString();
					m_treeRoot->AddChildren(item);
				}
			}
			Wwise_ProjectDB_DeleteGameParameterArrayRef(arr);
		}

		void PopulateBusses()
		{
			uint32_t count = (uint32_t)Wwise_ProjectDB_GetBusCount();
			void* arr = (void*)Wwise_ProjectDB_GetAllBusRef();
			for (uint32_t i = 0; i < count; i++)
			{
				const WwiseCRefBus* ref = Wwise_ProjectDB_GetBus(arr, i);
				if (ref)
				{
					WwiseBusPtr item = WwiseBus::Create();
					item->GUID = ref->busGuid->ToString().String;
					item->Name = ref->busName;
					item->Path = ref->busPath;
					item->ShortID = (uint32_t)ref->busShortId;
					m_treeRoot->AddChildren(item);
				}
			}
			Wwise_ProjectDB_DeleteBusArrayRef(arr);
		}

		void PopulateAuxBusses()
		{
			uint32_t count = (uint32_t)Wwise_ProjectDB_GetAuxBusCount();
			void* arr = (void*)Wwise_ProjectDB_GetAllAuxBusRef();
			for (uint32_t i = 0; i < count; i++)
			{
				const WwiseCRefAuxBus* ref = Wwise_ProjectDB_GetAuxBus(arr, i);
				if (ref)
				{
					WwiseAuxBusPtr item = WwiseAuxBus::Create();
					item->GUID = ref->auxBusGuid->ToString().String;
					item->Name = ref->auxBusName;
					item->Path = ref->auxBusPath;
					item->ShortID = (uint32_t)ref->auxBusShortId;
					m_treeRoot->AddChildren(item);
				}
			}
			Wwise_ProjectDB_DeleteAuxBusArrayRef(arr);
		}

	private:
		std::string m_rootOutputPath;
		std::string m_platform;
	};
}

#endif // #ifdef EE_USES_WWISE