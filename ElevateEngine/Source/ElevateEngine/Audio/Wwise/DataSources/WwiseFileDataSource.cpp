
#include "WwiseFileDataSource.h"

#include <ElevateEngine/Audio/Wwise/WwiseItem.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <rapidxml.hpp>
#include <flxml.h>
#include <flxml/utils.h>
#include <flxml/wrappers.h>

import Elevate.Foundations;

#define WWISE_WORKUNIT_EXTENSION ".wwu"

namespace fs = std::filesystem;

namespace Elevate
{
	void WwiseFileDataSource::RefreshSource()
	{
		CoreLogger::Info("Getting Wwise Project Info from Files...");

		m_treeRoot.reset(new WwiseItem());
		m_treeRoot->Type = WwiseType::TreeRoot;
		m_treeRoot->IsOnDisk = true;

		fs::path basePath = m_projectPath;
		if (!fs::is_directory(basePath))
		{
			CoreLogger::Error("ERROR (WwiseFileDataSource::RefreshSource()) : The provided project path is not a valid directory : {}", basePath.string());
			return;
		}

		for (const auto& entry : fs::directory_iterator(basePath))
		{
			ProcessRootFolder(entry);
		}

		CoreLogger::Trace("Wwise Project File Analysed.");
	}

	void WwiseFileDataSource::ProcessRootFolder(const std::filesystem::path& rootFolder)
	{
		// todo avoid checking useless folders like cache and others
		if (!fs::is_directory(rootFolder) || !IsValidDirectory(rootFolder.stem().string()))
		{
			return; // We do not have a directory
		}

		WwiseItemPtr folderItem = WwiseItem::Create();
		folderItem->Name = rootFolder.filename().string();
		folderItem->Type = WwiseType::RootDirectory;
		folderItem->IsOnDisk = true;
		m_treeRoot->AddChildren(folderItem);

		for (const auto& entry : fs::directory_iterator(rootFolder))
		{
			if (fs::is_directory(entry))
			{
				for (const auto& nested : fs::recursive_directory_iterator(entry))
				{
					ProcessWorkUnit(folderItem, nested);
				}
			}
			else
			{
				ProcessWorkUnit(folderItem, entry);
			}
		}
	}

	void WwiseFileDataSource::ProcessWorkUnit(WwiseItemPtr parent, const std::filesystem::path& workUnitPath)
	{
		if (workUnitPath.extension() != WWISE_WORKUNIT_EXTENSION)
		{
			return;
		}

		rapidxml::file<> workUnitFile(workUnitPath.string().c_str());
		flxml::xml_document<> doc;
		doc.parse<0>(workUnitFile.data());

		// Get the second node as the first one is the xml
		// todo check the document type to check if really workunit
		auto optDocNode = doc.first_node();
		if (!optDocNode)
			return;
		flxml::xml_node<char>* docNode = optDocNode.get();

		auto optTypeNode = docNode->first_node();
		if (!optTypeNode)
			return;
		flxml::xml_node<char>* typeNode = optTypeNode.get();

		auto optWorkUnitNode = typeNode->first_node();
		if (!optWorkUnitNode)
			return;
		flxml::xml_node<char>* workUnitNode = optWorkUnitNode.get();

		auto optIdAttr = workUnitNode->first_attribute("ID");

		WwiseItemPtr workUnitItem = WwiseItem::Create();
		workUnitItem->Name = workUnitPath.stem().string();
		workUnitItem->Type = WwiseType::WorkUnit;
		workUnitItem->IsOnDisk = true;

		if (optIdAttr)
		{
			workUnitItem->GUID = optIdAttr.get()->value();
		}

		parent->AddChildren(workUnitItem);

		auto optChildrenListNode = workUnitNode->first_node("ChildrenList");
		if (optChildrenListNode)
		{
			for (auto child = optChildrenListNode->first_node(); child; child = child->next_sibling())
			{
				if (child)
				{
					ProcessNode(workUnitItem, child.get());
				}
			}
		}

		doc.clear();
	}

	void Elevate::WwiseFileDataSource::ProcessNode(WwiseItemPtr parent, rapidxml::xml_node<char>* node)
	{
		WwiseType type = GetTypeFromName(std::string(node->name()));

		WwiseItemPtr item = nullptr;
		switch (type)
		{
		case WwiseType::Bus:
			item = ProcessBus(parent, node);
			break;
		case WwiseType::AuxBus:
			item = ProcessAuxBus(parent, node);
			break;
		case WwiseType::Event:
			item = ProcessEvent(parent, node);
			break;
		case WwiseType::SoundBank:
			item = ProcessSoundBank(parent, node);
			break;
		case WwiseType::StateGroup:
			item = ProcessStateGroup(parent, node);
			break;
		case WwiseType::State:
			item = ProcessState(parent, node);
			break;
		case WwiseType::SwitchGroup:
			item = ProcessSwitchGroup(parent, node);
			break;
		case WwiseType::Switch:
			item = ProcessSwitch(parent, node);
			break;
		case WwiseType::GameParameter:
			item = WwiseGameParameter::Create();
			break;
		case WwiseType::VirtualFolder:
			item = WwiseItem::Create();
			item->Type = WwiseType::VirtualFolder;
			break;
		case WwiseType::WorkUnit:
			item = WwiseItem::Create();
			item->Type = WwiseType::WorkUnit;
			break;
		default:
			return;
		}

		if (item)
		{
			item->IsOnDisk = true;

			auto optName = node->first_attribute("Name");
			auto optId = node->first_attribute("ID");
			auto optShortId = node->first_attribute("ShortID");

			if (optName)
			{
				item->Name = optName->value();
			}
			if (optId)
			{
				item->GUID = optId->value();
			}
			if (optShortId)
			{
				const std::string_view sv(optShortId->value());
				uint32_t parsedId = 0;
				auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), parsedId);
				if (ec == std::errc{})
				{
					item->ShortID = parsedId;
				}
			}
			parent->AddChildren(item);

			if (item->IsDirectory())
			{
				auto optChildrenList = node->first_node("ChildrenList");
				if (optChildrenList)
				{
					for (auto child = optChildrenList->first_node(); child; child = child->next_sibling())
					{
						if (child)
						{
							ProcessNode(item, child.get());
						}
					}
				}
			}
		}
	}

	WwiseItemPtr WwiseFileDataSource::ProcessBus(WwiseItemPtr parent, flxml::xml_node<>* node)
	{
		return WwiseBus::Create();
	}

	WwiseItemPtr WwiseFileDataSource::ProcessAuxBus(WwiseItemPtr parent, flxml::xml_node<>* node)
	{
		return WwiseAuxBus::Create();
	}

	WwiseItemPtr WwiseFileDataSource::ProcessEvent(WwiseItemPtr parent, flxml::xml_node<>* node)
	{
		return WwiseEvent::Create();
	}

	WwiseItemPtr WwiseFileDataSource::ProcessSoundBank(WwiseItemPtr parent, flxml::xml_node<>* node)
	{
		return WwiseSoundbank::Create();
	}

	WwiseItemPtr WwiseFileDataSource::ProcessStateGroup(WwiseItemPtr parent, flxml::xml_node<>* node)
	{
		return WwiseStateGroup::Create();
	}

	WwiseItemPtr WwiseFileDataSource::ProcessState(WwiseItemPtr parent, flxml::xml_node<>* node)
	{
		return WwiseState::Create();
	}

	WwiseItemPtr WwiseFileDataSource::ProcessSwitchGroup(WwiseItemPtr parent, flxml::xml_node<>* node)
	{
		return WwiseSwitchGroup::Create();
	}

	WwiseItemPtr WwiseFileDataSource::ProcessSwitch(WwiseItemPtr parent, flxml::xml_node<>* node)
	{
		return WwiseSwitch::Create();
	}

	bool WwiseFileDataSource::IsValidDirectory(std::string directoryName)
	{
		constexpr std::array<std::string_view, 6> validDirectories = {"Busses", "Events", "SoundBanks", "States", "Switches"};

		for (const auto& name : validDirectories)
		{
			if (name == directoryName)
			{
				return true;
			}
		}
		return false;
	}

	WwiseType WwiseFileDataSource::GetTypeFromName(std::string name)
	{
		if (name == "Bus")
			return WwiseType::Bus;
		if (name == "AuxBus")
			return WwiseType::AuxBus;
		else if (name == "SoundBank")
			return WwiseType::SoundBank;
		else if (name == "WorkUnit")
			return WwiseType::WorkUnit;
		else if (name == "AudioDevice")
			return WwiseType::AudioDevice;
		else if (name == "Event")
			return WwiseType::Event;
		else if (name == "SwitchGroup")
			return WwiseType::SwitchGroup;
		else if (name == "Switch")
			return WwiseType::Switch;
		else if (name == "StateGroup")
			return WwiseType::StateGroup;
		else if (name == "State")
			return WwiseType::State;
		else if (name == "GameParameter")
			return WwiseType::GameParameter;
		else if (name == "Effect")
			return WwiseType::Effect;
		else if (name == "Trigger")
			return WwiseType::Trigger;
		else if (name == "Folder")
			return WwiseType::VirtualFolder;
		else
			return WwiseType::Unknown;
	}

	void WwiseFileDataSource::InitializeSource()
	{
		RefreshSource();
	}
}