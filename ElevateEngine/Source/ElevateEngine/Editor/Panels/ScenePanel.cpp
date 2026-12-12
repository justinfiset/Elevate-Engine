module;

#include <glm/glm.hpp>			// iwyu: keep
#include <glm/gtc/type_ptr.hpp> // iwyu: keep

#include <algorithm>
#include <cmath>
#include <memory>
#include <format>
#include <vector>

#include <imgui.h>
#include <ImGuizmo.h>

#include <ElevateEngine/Editor/GizmoUtility.h>

module Elevate.Editor.Panels.ScenePanel;

#ifdef EE_EDITOR_BUILD

// Core
import Elevate.Core.Application;
import Elevate.Core.Objects.Object;
import Elevate.Core.Objects.ObjectPtr;
import Elevate.Core.Scene;
// Renderer
import Elevate.Renderer.Renderer;
import Elevate.Renderer.Camera;
import Elevate.Renderer.Framebuffers;
// Editor
import Elevate.Editor.Camera;
import Elevate.Editor.Selection;

void Elevate::Editor::ScenePanel::OnImGuiRender()
{
	EditorPanel::OnImGuiRender();

	ImGui::Begin("Scene View", nullptr, ImGuiWindowFlags_MenuBar);

	if (ImGui::BeginMenuBar())
	{
		// Aspect Ratio Selection
		if (ImGui::BeginMenu(GuizmoOperationToString(m_CurrentEditorTool).c_str()))
		{
			// The numbers are matching ImGuizmo enums values
			ImGui::RadioButton("Translate", &m_CurrentEditorTool, 7);
			ImGui::RadioButton("Rotate", &m_CurrentEditorTool, 120);
			ImGui::RadioButton("Scale", &m_CurrentEditorTool, 896);
			ImGui::RadioButton("Universal", &m_CurrentEditorTool, 14463);
			ImGui::EndMenu();
		}

		// Permet d'aligner le prochain menu � gauche en fonction de la taille du texte
		ImGui::Dummy(ImVec2(ImGui::GetWindowSize().x - ImGui::CalcTextSize("XXX:XXX").x - ImGui::GetCursorPos().x - 10.0f, 0.0f));

		// Aspect Ratio Selection
		if (ImGui::BeginMenu(GetAspectRatioText(s_AspectRatioSettings[m_AspectRatioValue]).c_str()))
		{
			for (int i = 0; i < sizeof(s_AspectRatioSettings) / sizeof(s_AspectRatioSettings[0]); i++)
			{
				ImGui::RadioButton(GetAspectRatioText(s_AspectRatioSettings[i]).c_str(), &m_AspectRatioValue, i);
			}
			ImGui::EndMenu();
		}
		ImGui::EndMenuBar();
	}

	ImVec2 contentRegion = ImGui::GetContentRegionAvail();

	if (contentRegion.x <= 0.0f || contentRegion.y <= 0.0f)
	{
		ImGui::End();
		return;
	}

	// we access the ImGui window size
	uint32_t window_width = static_cast<uint32_t>(contentRegion.x);
	uint32_t window_height = static_cast<uint32_t>(contentRegion.y);

	// Keeping the aspect ratio for the scene view
	const glm::ivec2 aspect = s_AspectRatioSettings[m_AspectRatioValue];
	const float arX = (float)aspect.x;
	const float arY = (float)aspect.y;
	const float qtX = window_width / arX;
	const float qtY = window_height / arY;
	if (qtX < qtY)
		window_height = (uint32_t)(qtX * arY);
	else
		window_width = (uint32_t)(qtY * arX);

	const ImGuiIO& io = ImGui::GetIO();
	const float scaleX = io.DisplayFramebufferScale.x > 0.0f ? io.DisplayFramebufferScale.x : 1.0f;
	const float scaleY = io.DisplayFramebufferScale.y > 0.0f ? io.DisplayFramebufferScale.y : 1.0f;
	const uint32_t framebufferWidth = std::max(1u, static_cast<uint32_t>(std::lround(window_width * scaleX)));
	const uint32_t framebufferHeight = std::max(1u, static_cast<uint32_t>(std::lround(window_height * scaleY)));

	auto& framebuffer = Renderer::GetMainFramebuffer();
	framebuffer.Rescale(framebufferWidth, framebufferHeight);
	Renderer::SetViewport(0, 0, framebufferWidth, framebufferHeight);

	Camera* cam = CameraManager::GetEditor();
	if (cam != nullptr && cam->GetProjection() != nullptr)
	{
		cam->GetProjection()->SetSize(window_width, window_height);
	}

	ImVec2 pos = ImGui::GetCursorScreenPos();
	ImGui::Image((ImTextureID)framebuffer.GetColorAttachmentHandle(), ImVec2((float)window_width, (float)window_height), ImVec2(0, 1), ImVec2(1, 0));

	const bool imageHovered = ImGui::IsItemHovered();
	const ImVec2 imageMin = ImGui::GetItemRectMin();
	const ImVec2 imageMax = ImGui::GetItemRectMax();
	const ImVec2 mousePos = ImGui::GetMousePos();

	// Viewport object picking (click to select). Skip when gizmo is active/hovered.
	if (Application::GetGameState() == EditorMode && imageHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGuizmo::IsOver() &&
		!ImGuizmo::IsUsingAny())
	{
		Camera* pickCam = CameraManager::GetEditor();
		auto sceneManager = Application::Get().GetServices().Resolve<SceneManager>();
		auto runtimeScene = sceneManager ? sceneManager->GetCurrentScene(SceneType::RuntimeScene) : nullptr;
		if (pickCam && pickCam->GetProjection() && runtimeScene)
		{
			const float localX = mousePos.x - imageMin.x;
			const float localY = mousePos.y - imageMin.y;
			const float viewW = (imageMax.x - imageMin.x);
			const float viewH = (imageMax.y - imageMin.y);
			if (localX >= 0.0f && localY >= 0.0f && localX < viewW && localY < viewH && viewW > 1.0f && viewH > 1.0f)
			{
				// NDC in [-1,1], flip Y (screen space top-left -> NDC top = +1)
				const float ndcX = (localX / viewW) * 2.0f - 1.0f;
				const float ndcY = 1.0f - (localY / viewH) * 2.0f;

				const glm::mat4 proj = pickCam->GetProjection()->GetProjectionMatrix();
				const glm::mat4 view = pickCam->GenViewMatrix();
				const glm::mat4 invVP = glm::inverse(proj * view);

				glm::vec4 nearPoint = invVP * glm::vec4(ndcX, ndcY, -1.0f, 1.0f);
				glm::vec4 farPoint = invVP * glm::vec4(ndcX, ndcY, 1.0f, 1.0f);
				if (std::abs(nearPoint.w) > 0.00001f)
					nearPoint /= nearPoint.w;
				if (std::abs(farPoint.w) > 0.00001f)
					farPoint /= farPoint.w;

				const glm::vec3 rayOrigin = glm::vec3(nearPoint);
				glm::vec3 rayDir = glm::vec3(farPoint - nearPoint);
				const float rayLen = glm::length(rayDir);
				if (rayLen > 0.00001f)
				{
					rayDir /= rayLen;

					std::shared_ptr<GameObject> best;
					float bestDist = 1e30f;

					std::vector<EEObjectPtr<GameObject>> stack;
					for (const auto& root : runtimeScene->GetRootObjects())
					{
						stack.push_back(root);
					}

					while (!stack.empty())
					{
						EEObjectPtr<GameObject> current = stack.back();
						stack.pop_back();
						if (!current)
							continue;

						auto go = current.ToShared();
						if (go)
						{
							// Simple AABB picking in world space (good enough for editor selection without an ID buffer).
							glm::vec3 center = go->GetPosition();
							glm::vec3 scale = glm::abs(go->GetScale());
							// Avoid zero-size boxes (cameras/empties)
							scale = glm::max(scale, glm::vec3(0.25f));
							glm::vec3 half = scale * 0.5f;
							glm::vec3 minB = center - half;
							glm::vec3 maxB = center + half;

							float tmin = 0.0f;
							float tmax = 100000.0f;
							bool hit = true;
							for (int axis = 0; axis < 3; ++axis)
							{
								const float originA = rayOrigin[axis];
								const float dirA = rayDir[axis];
								const float minA = minB[axis];
								const float maxA = maxB[axis];

								if (std::abs(dirA) < 0.0001f)
								{
									if (originA < minA || originA > maxA)
									{
										hit = false;
										break;
									}
								}
								else
								{
									float invD = 1.0f / dirA;
									float t1 = (minA - originA) * invD;
									float t2 = (maxA - originA) * invD;
									if (t1 > t2)
										std::swap(t1, t2);
									tmin = std::max(tmin, t1);
									tmax = std::min(tmax, t2);
									if (tmin > tmax)
									{
										hit = false;
										break;
									}
								}
							}

							if (hit && tmin >= 0.0f && tmin < bestDist)
							{
								bestDist = tmin;
								best = go;
							}

							for (const auto& child : go->GetChilds())
							{
								stack.push_back(child);
							}
						}
					}

					if (best)
					{
						Editor::Selection::SelectObject(best);
					}
				}
			}
		}
	}

	// ImGuizmo //////////////////////////////////////////
	if (Application::GetGameState() == EditorMode)
	{
		std::weak_ptr<EEObject> selectedObject = Editor::Selection::GetSelectedObject();
		std::shared_ptr<GameObject> selectedShared = nullptr;
		if (selectedObject.lock())
		{
			selectedShared = std::dynamic_pointer_cast<GameObject>(selectedObject.lock());
		}

		Camera* cam = CameraManager::GetEditor();
		if (selectedShared && cam)
		{
			ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
			ImGuizmo::SetOrthographic(false); // TODO SET DINAMICLY FROM THE EDITOR AND SETUP THE CAMERA ACCORDINGLY
			ImGuizmo::SetRect(pos.x, pos.y, (float)window_width, (float)window_height);

			glm::mat4 cameraProjection = cam->GetProjection()->GetProjectionMatrix();
			glm::mat4 cameraView = cam->GenViewMatrix();
			glm::mat4 entityMatrix = selectedShared->GenGlobalMatrix();

			// TODO SET VIA BUTTONS
			ImGuizmo::Manipulate(glm::value_ptr(cameraView), glm::value_ptr(cameraProjection), (ImGuizmo::OPERATION)m_CurrentEditorTool, ImGuizmo::WORLD,
				glm::value_ptr(entityMatrix));

			if (ImGuizmo::IsUsingAny())
			{
				selectedShared->SetFromGlobalMatrix(entityMatrix);
			}
		}
	}

	ImGui::End();
}

std::string Elevate::Editor::ScenePanel::GetAspectRatioText(glm::ivec2 ar)
{
	return (std::to_string(ar.x) + ":" + std::to_string(ar.y));
}

#endif // EE_EDITOR_BUILD
