/*------------------------------
| File: GamePanel.cpp
| Author: Chandler Mays
------------------------------*/
#include "GamePanel.h"

#include "Editor/SceneDocument.h"

#include "CaledonEngine/Systems/Rendering/Camera/Camera2D.h"
#include "CaledonEngine/Systems/Rendering/Renderer.h"
#include "CaledonEngine/Systems/Rendering/RenderingSubsystem.h"
#include "CaledonEngine/Systems/Rendering/Resources/Texture.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"

#include <ImGUI/imgui.h>

#include <algorithm>
#include <cstdint>
#include <string>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*--------------------------------------------------------------------
| --- Constructor: Constructs the Game panel with default values --- |
--------------------------------------------------------------------*/
CaledonEditor::GamePanel::GamePanel(SceneDocument& document, CaledonEngine::RenderingSubsystem& rendering)
	: m_document{ document }
	, m_rendering{ rendering }
	, m_pTarget{ nullptr }
	, m_targetWidth{ 0 }
	, m_targetHeight{ 0 }
	, m_isFocused{ false }
{
}

/*--------------------------------------------------------------------------------------------------
| --- Draw: Draws the panel: the main camera's view letterboxed into the whole panel (the bars --- |
| ---       are black), with a note over it when the scene has no main camera or several. A    --- |
| ---       hidden panel (another tab in front, or collapsed) renders nothing                  --- |
--------------------------------------------------------------------------------------------------*/
void CaledonEditor::GamePanel::Draw(bool* pOpen)
{
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	const bool isVisible = ImGui::Begin(kWindowName, pOpen, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	ImGui::PopStyleVar();

	m_isFocused = isVisible && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
	if (!isVisible)
	{
		ImGui::End();
		return;
	}

	const ImVec2 available = ImGui::GetContentRegionAvail();
	const int width = std::max(1, static_cast<int>(available.x));
	const int height = std::max(1, static_cast<int>(available.y));
	const ImVec2 imageMin = ImGui::GetCursorScreenPos();
	const ImVec2 imageMax(imageMin.x + static_cast<float>(width), imageMin.y + static_cast<float>(height));

	// Clicking the view focuses the panel (and so lets the game read the keyboard)
	ImGui::InvisibleButton("##GameViewport", ImVec2(static_cast<float>(width), static_cast<float>(height)));

	EnsureTarget(width, height);

	ImDrawList* pDrawList = ImGui::GetWindowDrawList();
	const CaledonEngine::Scene* pScene = m_document.GetScene();
	CaledonEngine::CameraRenderResult result;
	if (pScene && m_pTarget)
	{
		result = m_rendering.RenderMainCamera(*pScene, m_pTarget.get());
		const ImTextureID textureId = static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(m_pTarget->GetNativeHandle()));
		pDrawList->AddImage(textureId, imageMin, imageMax);
	}
	else
	{
		pDrawList->AddRectFilled(imageMin, imageMax, IM_COL32(0, 0, 0, 255));
	}

	// The notes, over the view
	std::string note;
	if (pScene && !result.pCamera)
	{
		note = "No main camera. Add a Camera2D with IsMain set to the scene.";
	}
	else if (result.mainCameraCount > 1)
	{
		const CaledonEngine::GameObject* pOwner = result.pCamera->GetOwner();
		note = std::to_string(result.mainCameraCount) + " main cameras; showing the first in the Hierarchy ('" + (pOwner ? pOwner->GetName() : std::string{}) + "')";
	}

	if (!note.empty())
	{
		const ImVec2 textSize = ImGui::CalcTextSize(note.c_str());
		const bool isCentered = (result.pCamera == nullptr);
		const ImVec2 textPosition = isCentered
			? ImVec2(imageMin.x + (static_cast<float>(width) - textSize.x) * 0.5f, imageMin.y + (static_cast<float>(height) - textSize.y) * 0.5f)
			: ImVec2(imageMin.x + 8.0f, imageMin.y + 8.0f);
		pDrawList->AddRectFilled(ImVec2(textPosition.x - 6.0f, textPosition.y - 4.0f), ImVec2(textPosition.x + textSize.x + 6.0f, textPosition.y + textSize.y + 4.0f), IM_COL32(0, 0, 0, 170), 4.0f);
		pDrawList->AddText(textPosition, isCentered ? IM_COL32(220, 220, 220, 255) : IM_COL32(250, 200, 90, 255), note.c_str());
	}

	ImGui::End();
}

/*----------------------------------------------------------------------
| --- IsFocused: Checks if the panel had keyboard focus this frame --- |
----------------------------------------------------------------------*/
bool CaledonEditor::GamePanel::IsFocused() const noexcept
{
	return m_isFocused;
}

/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*----------------------------------------------------------------------------------------------
| --- EnsureTarget: Remakes the render target when the panel's size changes (at least 1x1) --- |
----------------------------------------------------------------------------------------------*/
void CaledonEditor::GamePanel::EnsureTarget(int width, int height)
{
	if (m_pTarget && width == m_targetWidth && height == m_targetHeight)
		return;

	CaledonEngine::Renderer* pRenderer = m_rendering.GetRenderer();
	m_pTarget = pRenderer ? pRenderer->CreateRenderTarget(width, height) : nullptr;
	m_targetWidth = width;
	m_targetHeight = height;
}
