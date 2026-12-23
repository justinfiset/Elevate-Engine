module;

#include <cstdint>
#include <fstream>
#include <filesystem>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <typeindex>
#include <unordered_set>
#include <utility>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <rapidjson/document.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

module Elevate.Core.Scene;

import Elevate.Core.Objects.Object;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Transform.ITransformable;
import Elevate.Core.Types.TypeField;
import Elevate.Core.Types.TypeLayout;
import Elevate.Core.Types.TypeRegistry;
import Elevate.Foundations.Bytes;
import Elevate.Foundations.CoreLogger;
import Elevate.Foundations.Guid;
import Elevate.Foundations.Paths;
import Elevate.Serialization.JsonSerializer;
import Elevate.Serialization.PropertyField;

namespace fs = std::filesystem;

namespace Elevate
{
	namespace
	{
		constexpr const char* SceneFormatId = "ElevateScene";
		constexpr uint32_t SceneFormatVersion = 1;

		using Allocator = rapidjson::Document::AllocatorType;
		using GuidObjectMap = std::map<Guid, std::shared_ptr<GameObject>>;

		struct ComponentRecord
		{
			std::string Type;
			std::string Persistence;
			PropertySet Properties;
		};

		struct ObjectRecord
		{
			Guid ObjectGuid;
			std::string Name;
			std::string ParentGuid;
			glm::vec3 Position{0.0f};
			glm::quat Rotation{1.0f, 0.0f, 0.0f, 0.0f};
			glm::vec3 Scale{1.0f};
			std::vector<ComponentRecord> Components;
		};

		struct SceneRecord
		{
			Guid SceneGuid;
			std::string Name;
			std::string SkyboxPath;
			std::vector<ObjectRecord> Objects;
		};

		SceneSerializer::EnvironmentLoader s_environmentLoader = nullptr;
		SceneSerializer::EnvironmentPathGetter s_environmentPathGetter = nullptr;

		void AddStringMember(rapidjson::Value& object, const char* name, const std::string& value, Allocator& allocator)
		{
			rapidjson::Value key(name, allocator);
			object.AddMember(key, rapidjson::Value(value.c_str(), allocator), allocator);
		}

		rapidjson::Value ToJson(const glm::vec3& value, Allocator& allocator)
		{
			rapidjson::Value array(rapidjson::kArrayType);
			array.PushBack(static_cast<double>(value.x), allocator);
			array.PushBack(static_cast<double>(value.y), allocator);
			array.PushBack(static_cast<double>(value.z), allocator);
			return array;
		}

		rapidjson::Value ToJson(const glm::quat& value, Allocator& allocator)
		{
			rapidjson::Value array(rapidjson::kArrayType);
			array.PushBack(static_cast<double>(value.x), allocator);
			array.PushBack(static_cast<double>(value.y), allocator);
			array.PushBack(static_cast<double>(value.z), allocator);
			array.PushBack(static_cast<double>(value.w), allocator);
			return array;
		}

		bool ReadStringMember(const rapidjson::Value& object, const char* name, std::string& out)
		{
			const auto member = object.FindMember(name);
			if (member == object.MemberEnd() || !member->value.IsString())
			{
				return false;
			}

			out = member->value.GetString();
			return true;
		}

		bool ReadVec3(const rapidjson::Value& value, glm::vec3& out)
		{
			if (!value.IsArray() || value.Size() != 3)
			{
				return false;
			}

			for (rapidjson::SizeType i = 0; i < value.Size(); ++i)
			{
				if (!value[i].IsNumber())
				{
					return false;
				}
			}

			out = glm::vec3(static_cast<float>(value[0].GetDouble()), static_cast<float>(value[1].GetDouble()), static_cast<float>(value[2].GetDouble()));

			return true;
		}

		bool ReadQuat(const rapidjson::Value& value, glm::quat& out)
		{
			if (!value.IsArray() || value.Size() != 4)
			{
				return false;
			}

			for (rapidjson::SizeType i = 0; i < value.Size(); ++i)
			{
				if (!value[i].IsNumber())
				{
					return false;
				}
			}

			// GLM stores quaternions as (w, x, y, z); the file uses (x, y, z, w).
			out = glm::quat(static_cast<float>(value[3].GetDouble()), static_cast<float>(value[0].GetDouble()), static_cast<float>(value[1].GetDouble()),
				static_cast<float>(value[2].GetDouble()));

			return true;
		}

		bool ReadMemberVec3(const rapidjson::Value& object, const char* name, glm::vec3& out)
		{
			const auto member = object.FindMember(name);
			return member != object.MemberEnd() && ReadVec3(member->value, out);
		}

		bool ReadMemberQuat(const rapidjson::Value& object, const char* name, glm::quat& out)
		{
			const auto member = object.FindMember(name);
			return member != object.MemberEnd() && ReadQuat(member->value, out);
		}

		std::string GetComponentTypeName(const Component* component)
		{
			const std::type_index type = component->GetTypeIndex();

			for (const auto& pair : TypeRegistry::GetEntries())
			{
				const TypeRegistry::Entry& entry = pair.second;
				if (entry.type == type && !entry.name.empty())
				{
					return entry.name;
				}
			}

			return component->GetName();
		}

		ComponentTypeTrait* FindComponentTrait(const std::string& typeName)
		{
			for (auto& pair : TypeRegistry::GetEntries())
			{
				TypeRegistry::Entry& entry = pair.second;
				if (entry.name != typeName)
				{
					continue;
				}

				if (ComponentTypeTrait* trait = entry.GetTrait<ComponentTypeTrait>())
				{
					return trait;
				}
			}

			return nullptr;
		}

		void CaptureObjectTree(
			const EEObjectPtr<GameObject>& object, const std::string& parentGuid, std::vector<ObjectRecord>& objects, std::unordered_set<Guid>& visited)
		{
			if (!object)
			{
				return;
			}

			const Guid objectGuid = object->GetGuid();
			if (!visited.insert(objectGuid).second)
			{
				CoreLogger::Warn("SceneSerializer: duplicate object guid '{}' was skipped.", objectGuid.ToString());
				return;
			}

			ObjectRecord record;
			record.ObjectGuid = objectGuid;
			record.Name = object->GetName();
			record.ParentGuid = parentGuid;
			record.Position = object->GetTransform().GetPosition();
			record.Rotation = object->GetTransform().GetRotationQuat();
			record.Scale = object->GetTransform().GetScale();

			for (const Component* component : object->GetComponents())
			{
				ComponentRecord componentRecord;
				componentRecord.Type = GetComponentTypeName(component);
				componentRecord.Persistence = component->GetPersistenceData();
				componentRecord.Properties = component->GetProperties();
				record.Components.push_back(std::move(componentRecord));
			}

			const std::string guidString = objectGuid.ToString();
			objects.push_back(std::move(record));

			for (const auto& child : object->GetChilds())
			{
				CaptureObjectTree(child, guidString, objects, visited);
			}
		}

		void DestroyObjectTree(GameObject* object)
		{
			if (!object)
			{
				return;
			}

			const std::vector<Component*> components = object->GetComponents();
			for (Component* component : components)
			{
				if (!component)
				{
					continue;
				}

				const GameObjectComponentDestructor destructor = component->GetDestructor();
				if (destructor)
				{
					destructor(object);
				}
			}

			const auto children = object->GetChilds();
			for (const auto& child : children)
			{
				DestroyObjectTree(child.get());
			}

			object->Destroy();
		}

		void ClearScene(Scene& scene)
		{
			const std::vector<EEObjectPtr<GameObject>> roots = scene.GetRootObjects();
			for (const auto& root : roots)
			{
				DestroyObjectTree(root.get());
				scene.RemoveFromRoot(root);
			}
		}

		void FixupObjectPointers(const std::vector<TypeField>& fields, const void* parentData, const GuidObjectMap& objects)
		{
			for (const TypeField& field : fields)
			{
				const void* data = field.data;
				if (!data && parentData)
				{
					data = static_cast<const char*>(parentData) + field.offset;
				}

				if (!data)
				{
					continue;
				}

				if (field.type == EngineDataType::ObjectPtr)
				{
					IEEObjectPtr* objectPtr = static_cast<IEEObjectPtr*>(const_cast<void*>(data));
					const auto found = objects.find(objectPtr->GetGuid());
					if (found != objects.end())
					{
						objectPtr->SetObject(found->second);
					}
				}
				else if (field.type == EngineDataType::Array && field.elementType == EngineDataType::ObjectPtr && field.GetArraySize && field.GetElementAddress)
				{
					const size_t count = field.GetArraySize(data);
					for (size_t i = 0; i < count; ++i)
					{
						const void* elementData = field.GetElementAddress(data, i);
						if (!elementData)
						{
							continue;
						}

						IEEObjectPtr* objectPtr = static_cast<IEEObjectPtr*>(const_cast<void*>(elementData));
						const auto found = objects.find(objectPtr->GetGuid());
						if (found != objects.end())
						{
							objectPtr->SetObject(found->second);
						}
					}
				}

				const void* childParent = data;
				if (field.GetPointee)
				{
					childParent = field.GetPointee(data);
				}

				if (!field.children.empty() && childParent)
				{
					FixupObjectPointers(field.children, childParent, objects);
				}
			}
		}

		bool ParseScene(const rapidjson::Value& document, SceneRecord& out)
		{
			std::string format;
			if (!ReadStringMember(document, "format", format) || format != SceneFormatId)
			{
				CoreLogger::Error("SceneSerializer: unsupported scene format.");
				return false;
			}

			const auto version = document.FindMember("version");
			if (version == document.MemberEnd() || !version->value.IsUint() || version->value.GetUint() != SceneFormatVersion)
			{
				CoreLogger::Error("SceneSerializer: unsupported scene version.");
				return false;
			}

			ReadStringMember(document, "name", out.Name);
			ReadStringMember(document, "skybox", out.SkyboxPath);

			std::string sceneGuidString;
			if (ReadStringMember(document, "guid", sceneGuidString))
			{
				out.SceneGuid = Guid::FromString(sceneGuidString);
			}

			const auto objects = document.FindMember("objects");
			if (objects == document.MemberEnd() || !objects->value.IsArray())
			{
				CoreLogger::Error("SceneSerializer: scene file has no object array.");
				return false;
			}

			std::unordered_set<Guid> visited;
			JsonSerializer serializer;

			for (rapidjson::SizeType i = 0; i < objects->value.Size(); ++i)
			{
				const rapidjson::Value& objectValue = objects->value[i];
				if (!objectValue.IsObject())
				{
					continue;
				}

				ObjectRecord record;
				std::string guidString;
				if (!ReadStringMember(objectValue, "guid", guidString))
				{
					CoreLogger::Error("SceneSerializer: object {} has no guid.", i);
					return false;
				}

				record.ObjectGuid = Guid::FromString(guidString);
				if (!record.ObjectGuid.IsValid())
				{
					CoreLogger::Error("SceneSerializer: object {} has an invalid guid.", i);
					return false;
				}

				if (!visited.insert(record.ObjectGuid).second)
				{
					CoreLogger::Error("SceneSerializer: duplicate object guid '{}'.", guidString);
					return false;
				}

				ReadStringMember(objectValue, "name", record.Name);
				ReadStringMember(objectValue, "parent", record.ParentGuid);

				if (!ReadMemberVec3(objectValue, "position", record.Position) || !ReadMemberQuat(objectValue, "rotation", record.Rotation) ||
					!ReadMemberVec3(objectValue, "scale", record.Scale))
				{
					CoreLogger::Error("SceneSerializer: object '{}' has an invalid transform.", record.Name);
					return false;
				}

				if (record.Name.empty())
				{
					record.Name = guidString;
				}

				const auto components = objectValue.FindMember("components");
				if (components != objectValue.MemberEnd() && components->value.IsArray())
				{
					for (rapidjson::SizeType componentIndex = 0; componentIndex < components->value.Size(); ++componentIndex)
					{
						const rapidjson::Value& componentValue = components->value[componentIndex];
						if (!componentValue.IsObject())
						{
							continue;
						}

						ComponentRecord componentRecord;
						std::string propertiesString;

						if (!ReadStringMember(componentValue, "type", componentRecord.Type) ||
							!ReadStringMember(componentValue, "properties", propertiesString))
						{
							CoreLogger::Warn("SceneSerializer: skipping malformed component on '{}'.", record.Name);
							continue;
						}

						if (!serializer.Deserialize(ByteUtils::FromString(propertiesString), componentRecord.Properties))
						{
							CoreLogger::Warn("SceneSerializer: skipping component '{}' with invalid properties.", componentRecord.Type);
							continue;
						}

						ReadStringMember(componentValue, "persistence", componentRecord.Persistence);
						record.Components.push_back(std::move(componentRecord));
					}
				}

				out.Objects.push_back(std::move(record));
			}

			return true;
		}

		bool LoadSceneDocument(const rapidjson::Value& document, Scene& scene, std::optional<EditorViewRecord>* outView, bool* outNeedsGuidPersist)
		{
			if (outView)
			{
				outView->reset();
			}

			if (outNeedsGuidPersist)
			{
				*outNeedsGuidPersist = false;
			}

			SceneRecord record;
			if (!ParseScene(document, record))
			{
				return false;
			}

			if (record.SceneGuid.IsValid())
			{
				scene.SetGuid(record.SceneGuid);
			}
			else
			{
				// Legacy scene files did not store a scene guid.
				scene.SetGuid(Guid::New());

				if (outNeedsGuidPersist)
				{
					*outNeedsGuidPersist = true;
				}
			}

			const std::shared_ptr<Scene> scenePtr = std::static_pointer_cast<Scene>(scene.shared_from_this());

			if (!record.Name.empty())
			{
				scene.SetName(record.Name);
			}

			ClearScene(scene);

			const std::string normalizedSkybox = record.SkyboxPath.empty() ? std::string{} : PathResolver::ToVirtualPath(record.SkyboxPath);

			scene.SetSkyboxPath(normalizedSkybox);
			if (s_environmentLoader)
			{
				s_environmentLoader(scene, normalizedSkybox);
			}

			std::vector<std::shared_ptr<GameObject>> createdObjects;
			createdObjects.reserve(record.Objects.size());

			GuidObjectMap objects;

			for (const ObjectRecord& objectRecord : record.Objects)
			{
				const std::shared_ptr<GameObject> object = GameObject::Create(objectRecord.Name, scenePtr, nullptr);

				object->SetGuid(objectRecord.ObjectGuid);
				object->SetPosition(objectRecord.Position);
				object->SetRotationQuat(objectRecord.Rotation);
				object->SetScale(objectRecord.Scale);

				createdObjects.push_back(object);
				objects.emplace(objectRecord.ObjectGuid, object);
			}

			const std::vector<EEObjectPtr<GameObject>> staleRoots = scene.GetRootObjects();
			for (const auto& root : staleRoots)
			{
				scene.RemoveFromRoot(root);
			}

			for (const auto& object : createdObjects)
			{
				scene.AddRootObject(object);
			}

			for (size_t i = 0; i < record.Objects.size(); ++i)
			{
				const ObjectRecord& objectRecord = record.Objects[i];
				if (objectRecord.ParentGuid.empty())
				{
					continue;
				}

				const Guid parentGuid = Guid::FromString(objectRecord.ParentGuid);
				const auto parent = objects.find(parentGuid);
				if (parent == objects.end())
				{
					CoreLogger::Warn("SceneSerializer: parent '{}' for '{}' was not found.", objectRecord.ParentGuid, objectRecord.Name);
					continue;
				}

				createdObjects[i]->SetParent(parent->second, ReparentMode::KeepLocalTransform);
			}

			for (size_t i = 0; i < record.Objects.size(); ++i)
			{
				GameObject* gameObject = createdObjects[i].get();

				for (const ComponentRecord& componentRecord : record.Objects[i].Components)
				{
					ComponentTypeTrait* trait = FindComponentTrait(componentRecord.Type);
					if (!trait || !trait->factory)
					{
						CoreLogger::Warn("SceneSerializer: unknown component type '{}' was skipped.", componentRecord.Type);
						continue;
					}

					// A dependency may already have created this component.
					// Reuse it instead of triggering AddComponent's duplicate-component error.
					Component* component = trait->getter ? static_cast<Component*>(trait->getter(gameObject)) : nullptr;

					if (!component)
					{
						component = static_cast<Component*>(trait->factory(gameObject));
					}

					if (!component)
					{
						CoreLogger::Warn("SceneSerializer: failed to create component '{}'.", componentRecord.Type);
						continue;
					}

					component->SetFromProperties(componentRecord.Properties);
					component->SetPersistenceData(componentRecord.Persistence);
				}
			}

			for (const auto& object : createdObjects)
			{
				for (Component* component : object->GetComponents())
				{
					const TypeLayout layout = component->GetLayout();
					FixupObjectPointers(layout.GetFields(), nullptr, objects);
				}
			}

			// Init() registers components with systems (lighting, physics, camera
			// manager), so run it again after the saved state has been applied.
			for (const auto& object : createdObjects)
			{
				for (Component* component : object->GetComponents())
				{
					component->Reinitialize();
				}
			}

			const auto view = document.FindMember("editorView");
			if (outView && view != document.MemberEnd() && view->value.IsObject())
			{
				EditorViewRecord editorView;
				if (ReadMemberVec3(view->value, "position", editorView.Position) && ReadMemberQuat(view->value, "rotation", editorView.Rotation))
				{
					*outView = editorView;
				}
			}

			return true;
		}
	}

	void SceneSerializer::SetEnvironmentCallbacks(EnvironmentLoader loader, EnvironmentPathGetter pathGetter)
	{
		s_environmentLoader = loader;
		s_environmentPathGetter = pathGetter;
	}

	void SceneSerializer::Clear(Scene& scene)
	{
		ClearScene(scene);
	}

	void SceneSerializer::ApplyEnvironment(Scene& scene, const std::string& skyboxPath)
	{
		if (s_environmentLoader)
		{
			s_environmentLoader(scene, skyboxPath);
		}
	}

	std::optional<std::string> SceneSerializer::SerializeToMemory(const Scene& scene)
	{
		rapidjson::Document document;
		document.SetObject();

		Allocator& allocator = document.GetAllocator();

		AddStringMember(document, "format", SceneFormatId, allocator);
		document.AddMember("version", SceneFormatVersion, allocator);
		AddStringMember(document, "guid", scene.GetGuid().ToString(), allocator);
		AddStringMember(document, "name", scene.GetName(), allocator);
		AddStringMember(document, "type", std::to_string(static_cast<int>(scene.GetType())), allocator);

		std::string skyboxPath = s_environmentPathGetter ? s_environmentPathGetter(scene) : std::string{};

		if (skyboxPath.empty())
		{
			skyboxPath = scene.GetSkyboxPath();
		}

		if (!skyboxPath.empty())
		{
			AddStringMember(document, "skybox", PathResolver::ToVirtualPath(skyboxPath), allocator);
		}

		rapidjson::Value objects(rapidjson::kArrayType);

		std::vector<ObjectRecord> records;
		std::unordered_set<Guid> visited;

		for (const auto& root : scene.GetRootObjects())
		{
			CaptureObjectTree(root, std::string{}, records, visited);
		}

		JsonSerializer serializer;

		for (const ObjectRecord& record : records)
		{
			rapidjson::Value objectValue(rapidjson::kObjectType);

			AddStringMember(objectValue, "guid", record.ObjectGuid.ToString(), allocator);
			AddStringMember(objectValue, "name", record.Name, allocator);
			AddStringMember(objectValue, "parent", record.ParentGuid, allocator);

			rapidjson::Value position = ToJson(record.Position, allocator);
			rapidjson::Value rotation = ToJson(record.Rotation, allocator);
			rapidjson::Value scale = ToJson(record.Scale, allocator);

			objectValue.AddMember("position", position, allocator);
			objectValue.AddMember("rotation", rotation, allocator);
			objectValue.AddMember("scale", scale, allocator);

			rapidjson::Value components(rapidjson::kArrayType);

			for (const ComponentRecord& componentRecord : record.Components)
			{
				ByteBuffer buffer;
				if (!serializer.Serialize(componentRecord.Properties, buffer))
				{
					CoreLogger::Warn("SceneSerializer: failed to write component '{}'.", componentRecord.Type);
					continue;
				}

				rapidjson::Value componentValue(rapidjson::kObjectType);

				AddStringMember(componentValue, "type", componentRecord.Type, allocator);
				AddStringMember(componentValue, "properties", ByteUtils::ToString(buffer), allocator);

				if (!componentRecord.Persistence.empty())
				{
					AddStringMember(componentValue, "persistence", componentRecord.Persistence, allocator);
				}

				components.PushBack(componentValue, allocator);
			}

			objectValue.AddMember("components", components, allocator);
			objects.PushBack(objectValue, allocator);
		}

		document.AddMember("objects", objects, allocator);

		rapidjson::StringBuffer output;
		rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(output);

		if (!document.Accept(writer))
		{
			CoreLogger::Error("SceneSerializer: failed to serialize scene '{}'.", scene.GetName());
			return std::nullopt;
		}

		return std::string(output.GetString(), output.GetSize());
	}

	bool SceneSerializer::SaveToFile(const std::string& path, const Scene& scene, const EditorViewRecord* view)
	{
		std::optional<std::string> serialized = SerializeToMemory(scene);
		if (!serialized.has_value())
		{
			return false;
		}

		// Editor view data is only relevant to file-based editor saves.
		if (view)
		{
			rapidjson::Document document;
			document.Parse(serialized->c_str());

			if (document.HasParseError() || !document.IsObject())
			{
				CoreLogger::Error("SceneSerializer: failed to prepare editor view data for '{}'.", path);
				return false;
			}

			Allocator& allocator = document.GetAllocator();

			rapidjson::Value viewValue(rapidjson::kObjectType);
			rapidjson::Value position = ToJson(view->Position, allocator);
			rapidjson::Value rotation = ToJson(view->Rotation, allocator);

			viewValue.AddMember("position", position, allocator);
			viewValue.AddMember("rotation", rotation, allocator);

			document.AddMember("editorView", viewValue, allocator);

			rapidjson::StringBuffer output;
			rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(output);

			if (!document.Accept(writer))
			{
				CoreLogger::Error("SceneSerializer: failed to serialize editor view for '{}'.", path);
				return false;
			}

			serialized = std::string(output.GetString(), output.GetSize());
		}

		std::ofstream file(path, std::ios::binary);
		if (!file.is_open())
		{
			CoreLogger::Error("SceneSerializer: failed to open '{}' for writing.", path);
			return false;
		}

		file.write(serialized->data(), static_cast<std::streamsize>(serialized->size()));
		file.put('\n');

		if (!file.good())
		{
			CoreLogger::Error("SceneSerializer: failed while writing '{}'.", path);
			return false;
		}

		CoreLogger::Info("SceneSerializer: saved scene to '{}'.", path);
		return true;
	}

	bool SceneSerializer::LoadFromMemory(std::string_view data, Scene& scene)
	{
		rapidjson::Document document;
		document.Parse(data.data(), data.size());

		if (document.HasParseError() || !document.IsObject())
		{
			CoreLogger::Error("SceneSerializer: memory data is not a valid JSON scene.");
			return false;
		}

		return LoadSceneDocument(document, scene, nullptr, nullptr);
	}

	bool SceneSerializer::LoadFromFile(const std::string& path, Scene& scene, std::optional<EditorViewRecord>* outView)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file.is_open())
		{
			CoreLogger::Error("SceneSerializer: failed to open '{}' for reading.", path);
			return false;
		}

		const std::string contents((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

		if (file.bad())
		{
			CoreLogger::Error("SceneSerializer: failed while reading '{}'.", path);
			return false;
		}

		rapidjson::Document document;
		document.Parse(contents.data(), contents.size());

		if (document.HasParseError() || !document.IsObject())
		{
			CoreLogger::Error("SceneSerializer: '{}' is not a valid JSON scene file.", path);
			return false;
		}

		bool sceneGuidNeedsPersist = false;
		if (!LoadSceneDocument(document, scene, outView, &sceneGuidNeedsPersist))
		{
			return false;
		}

		if (sceneGuidNeedsPersist)
		{
			const EditorViewRecord* viewPtr = (outView && outView->has_value()) ? &outView->value() : nullptr;

			if (!SaveToFile(path, scene, viewPtr))
			{
				CoreLogger::Warn("SceneSerializer: failed to persist the scene guid for '{}'.", path);
			}
		}

		CoreLogger::Info("SceneSerializer: loaded scene from '{}'.", path);
		return true;
	}

	std::string SceneSerializer::FindSceneFileByGuid(const Guid& guid, const std::string& searchRoot)
	{
		if (!guid.IsValid())
		{
			return {};
		}

		std::error_code ec;
		const fs::path root(searchRoot);

		if (!fs::exists(root, ec) || !fs::is_directory(root, ec))
		{
			return {};
		}

		try
		{
			for (const auto& entry : fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied))
			{
				if (!entry.is_regular_file())
				{
					continue;
				}

				if (entry.path().extension() != ".eescene")
				{
					continue;
				}

				std::ifstream file(entry.path(), std::ios::binary);
				if (!file.is_open())
				{
					continue;
				}

				const std::string contents((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

				rapidjson::Document document;
				document.Parse(contents.data(), contents.size());

				if (document.HasParseError() || !document.IsObject())
				{
					continue;
				}

				std::string guidString;
				if (ReadStringMember(document, "guid", guidString) && Guid::FromString(guidString) == guid)
				{
					return entry.path().string();
				}
			}
		}
		catch (const fs::filesystem_error& e)
		{
			CoreLogger::Warn("SceneSerializer: could not scan '{}' for scenes: {}", root.string(), e.what());
		}

		return {};
	}
}