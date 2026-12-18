#include <memory>

// MATHS
#include <glm/glm.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "FirstPerson/FirstPersonCamera.h"
#include "FirstPerson/FirstPersonController.h"

#include <ElevateEngine.h>

#ifdef EE_USES_WWISE
import Elevate.Audio.Wwise.SoundEngine;
import Elevate.Audio.Wwise.AkBank;
import Elevate.Audio.Wwise.AkEventEmitter;
import Elevate.Audio.Wwise.WwiseEventAsset;
import Elevate.Audio.Wwise.WwiseSoundBankAsset;
#endif

import Elevate.Core.Scene;
import Elevate.Foundations.Paths;
import Elevate.Physics.SphereCollider;

class DebugLayer : public Elevate::SceneLayer
{
private:
	std::shared_ptr<Elevate::GameObject> m_DemoObject;
	std::shared_ptr<Elevate::GameObject> m_demoCube;
	std::shared_ptr<Elevate::GameObject> m_PointLightObject;

public:
	explicit DebugLayer(std::shared_ptr<Elevate::SceneManager> sceneManager) : SceneLayer(sceneManager, sceneManager->CreateScene("Demo Scene"))
	{
	}

	void OnAttach() override
	{
		// The saved scene is the source of truth for the sandbox: it contains the
		// player/weapon hierarchy and the backpack with its imported textures.
		// Module-interface registrars are not guaranteed to be emitted unless the
		// type is ODR-used, so force the component types used by the scene.
		Elevate::SphereCollider::EnsureTypeRegistration();
#ifdef EE_USES_WWISE
		Elevate::AkEventEmitter::EnsureTypeRegistration();
		Elevate::WwiseEventAsset::EnsureTypeRegistration();
		Elevate::WwiseSoundBankAsset::EnsureTypeRegistration();
#endif

		const auto scenePath = Elevate::PathResolver::Resolve("content://MyTestScene.eescene");
		if (Elevate::SceneSerializer::LoadFromFile(scenePath.string(), *m_scene))
		{
#ifdef EE_USES_WWISE
			// Init.bnk is loaded by the engine; the saved scene only contains emitters.
			auto audio = Elevate::GameObject::Create("Audio", m_scene);
			auto& globalBank = audio->AddComponent<Elevate::AkBank>();
			globalBank.SetBankName("Global");
#endif

			SceneLayer::OnAttach();
			return;
		}

		// Fallback sample scene when the saved scene is unavailable.
		auto& lighting = m_scene->EmplaceContext<Elevate::SceneLighting>();
		auto& env = m_scene->EmplaceContext<Elevate::SceneEnvironment>();
		env.SetSkybox("content://Cubemap/teide_reflections.sky");
		m_scene->SetSkyboxPath("content://Cubemap/teide_reflections.sky");
		// TODO impl dans un API a part entiere
		//tinyfd_messageBox(
		//    "Erreur",
		//    "Une erreur s'est produite lors de l'ex�cution.",
		//    "ok",
		//    "error",
		//    1
		//);

		Elevate::EEObjectPtr<Elevate::Shader> colorShader =
			Elevate::Shader::CreateFromFiles("engine://Shaders/DefaultLitShader.vert", "content://Shaders/ColorTest.frag");
		Elevate::MaterialPtr orangeEmissiveMat = Elevate::MaterialRegistry::LoadMaterial(colorShader);
		orangeEmissiveMat->Set("u_Color", glm::vec3(5.0f, 1.0f, 0.1f));

		auto addStaticBoxCollider = [](const std::shared_ptr<Elevate::GameObject>& object, const glm::vec3& size, const glm::vec3& center)
		{
			auto& collider = object->AddComponent<Elevate::BoxCollider>(size);
			collider.SetCenter(center);

			if (auto* rigidbody = object->GetComponent<Elevate::Rigidbody>())
			{
				rigidbody->SetType(Elevate::RigidbodyType::Static);
			}
		};

		auto emissiveCube = Elevate::GameObject::Create("Emissive Cube", m_scene);
		emissiveCube->AddComponent<Elevate::Model>(Elevate::PrimitiveType::Cube, orangeEmissiveMat);
		emissiveCube->SetPosition({3.0f, 1.0f, -4.0f});
		emissiveCube->SetScale({0.8f, 0.8f, 0.8f});
		addStaticBoxCollider(emissiveCube, glm::vec3(0.8f), glm::vec3(0.0f));

		// Backpack
		m_DemoObject = Elevate::GameObject::Create("Backpack", m_scene);
		// Use the default material so Model::Render() can apply the model's
		// imported material/texture bindings instead of overriding them.
		Elevate::Model& demoModel = m_DemoObject->AddComponent<Elevate::Model>("content://Models/backpack.obj");
		m_DemoObject->SetScale({0.45f, 0.45f, 0.45f});
		m_DemoObject->SetPosition({0.0f, 0.9f, -4.0f});
		addStaticBoxCollider(m_DemoObject, glm::vec3(1.68f, 2.08f, 1.56f), glm::vec3(0.0f, 0.26f, -0.42f));

		m_demoCube = Elevate::GameObject::Create("Cube", m_scene);
		Elevate::Model& demoModel1 = m_demoCube->AddComponent<Elevate::Model>(Elevate::PrimitiveType::Cube);
		// Keep the cube out of the player's capsule at spawn. The camera looks
		// along +X, so this puts the cube a couple of metres straight ahead.
		m_demoCube->SetPosition({2.0f, 0.6f, 0.0f});
		m_demoCube->SetRotation({0.0, -90.0f, 0.0f});
		addStaticBoxCollider(m_demoCube, glm::vec3(1.0f), glm::vec3(0.0f));

		// point light
		m_PointLightObject = Elevate::GameObject::Create("Point Light", m_scene);
		m_PointLightObject->SetParent(m_DemoObject);
		m_PointLightObject->SetPosition({-2.0f, 0.0f, 2.0f});
		Elevate::PointLight& pointLight = m_PointLightObject->AddComponent<Elevate::PointLight>(glm::vec3(1.0f, 1.0f, 1.0f));
		pointLight.SetIntensity(0.1f);

		auto m_dirLightObj = Elevate::GameObject::Create("Directional Light", m_scene);
		Elevate::DirectionalLight& dirLight = m_dirLightObj->AddComponent<Elevate::DirectionalLight>(glm::vec3(1.0f, 1.0f, 1.0f));
		dirLight.SetIntensity(1.0f);
		m_dirLightObj->SetPosition({7.0f, 4.0f, 6.0f});
		m_dirLightObj->SetRotation({0.0f, 45.0f, 45.0f});

		auto plane = Elevate::GameObject::Create("Terrain", m_scene);
		plane->AddComponent<Elevate::Model>(Elevate::PrimitiveType::Plane);
		plane->SetScale({30.0f, 1.0f, 30.0f});
		plane->SetPosition({0.0f, 0.1f, 0.0f});
		plane->AddComponent<Elevate::PlaneCollider>(glm::vec3(30.0f, 0.0f, 30.0f));
		if (auto* rigidbody = plane->GetComponent<Elevate::Rigidbody>())
		{
			rigidbody->SetType(Elevate::RigidbodyType::Static);
		}

		auto player = Elevate::GameObject::Create("Player", m_scene);
		auto* playerController = &player->AddComponent<Sandbox::FirstPersonController>();

		auto playerVisual = Elevate::GameObject::Create("Player Visual", m_scene, player);
		playerVisual->AddComponent<Elevate::Model>(
			playerController->GetCapsuleRadius(), playerController->GetCapsuleHalfHeight(), playerController->GetCapsuleCenterY());
		// Floor top is y=0.1 and the capsule is 1.7 tall, so the root must be
		// at 1.8 for the feet to rest on the floor instead of starting inside it.
		player->SetPosition({0.0f, 1.8f, 0.0f});

		auto* playerCollider = &player->AddComponent<Elevate::CapsuleCollider>(playerController->GetCapsuleRadius(), playerController->GetCapsuleHalfHeight());
		playerCollider->SetCenter({0.0f, playerController->GetCapsuleCenterY(), 0.0f});

		if (auto* rigidbody = player->GetComponent<Elevate::Rigidbody>())
		{
			rigidbody->SetType(Elevate::RigidbodyType::Kinematic);
		}

		auto playerCamera = Elevate::GameObject::Create("Player Camera", m_scene, player);
		playerCamera->AddComponent<Sandbox::FirstPersonCamera>();

#ifdef EE_USES_WWISE
		// Load Wwise sound banks used by this scene (Init.bnk is loaded by the engine).
		auto audio = Elevate::GameObject::Create("Audio", m_scene);
		auto& globalBank = audio->AddComponent<Elevate::AkBank>();
		globalBank.SetBankName("Global");
#endif

		SceneLayer::OnAttach();
	}

	void OnUpdate() override
	{
		SceneLayer::OnUpdate();
	}

	void OnEvent(Elevate::Event& event) override
	{
		switch (event.GetEventType())
		{
		case Elevate::EventType::KeyTyped:
		{
			Elevate::KeyPressedEvent kp = (Elevate::KeyPressedEvent&)event;
			if (kp.GetKeyCode() == Elevate::KeyCode::Space)
			{
				// Do something here...
			}
			break;
		}
		default:
			break;
		}

		SceneLayer::OnEvent(event);
	}
};

class SandboxApp : public Elevate::Application
{
public:
	SandboxApp()
	{
#ifdef EE_USES_WWISE
		Elevate::SoundEngine::SetImplementation(new Elevate::WwiseSoundEngine());
#endif
	}
	~SandboxApp() = default;

	void OnCreateLayers() override
	{
		auto sceneManager = GetServices().Resolve<Elevate::SceneManager>();
		PushLayer(new DebugLayer(sceneManager));
	}
};

Elevate::Application* Elevate::CreateApplication()
{
	return std::make_unique<SandboxApp>().release();
}
