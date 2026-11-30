/*------------------------------
| File: SceneViewPanel.cpp
| Author: Chandler Mays
------------------------------*/
#include "SceneViewPanel.h"

#include "Editor/EditorCommands.h"
#include "Editor/EditorSelection.h"
#include "Editor/EditorSettings.h"
#include "Editor/SceneDocument.h"

#include "CaledonEngine/Systems/Physics/Components/Collider2D.h"
#include "CaledonEngine/Systems/Physics/Shapes/PhysicsShapeGroup2D.h"
#include "CaledonEngine/Systems/Rendering/Camera/Camera2D.h"
#include "CaledonEngine/Systems/Rendering/Camera/CameraView2D.h"
#include "CaledonEngine/Systems/Rendering/Components/SpriteComponent.h"
#include "CaledonEngine/Systems/Rendering/Renderer.h"
#include "CaledonEngine/Systems/Rendering/RenderingSubsystem.h"
#include "CaledonEngine/Systems/Rendering/Resources/Texture.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/Transform.h"

#include <ImGUI/imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string>

namespace
{
	using namespace CaledonEngine;

	constexpr Color kBackgroundColor{ 38, 38, 42, 255 };						// Behind the scene (not a camera's color, so the camera bounds stand out)
	constexpr float kDragThreshold = 4.0f;										// How far (pixels) the left button moves before a click becomes a box select
	constexpr float kIconRadius = 8.0f;											// The icons' radius, in pixels
	constexpr float kGizmoLength = 80.0f;										// The arrows' shaft length, in pixels
	constexpr float kGizmoHeadLength = 12.0f;									// The arrowheads' length
	constexpr float kGizmoHeadWidth = 6.0f;										// Half the arrowheads' width
	constexpr float kGizmoCenterHalfSize = 7.0f;								// Half the free-move square's side
	constexpr float kGizmoHitDistance = 6.0f;									// How close (pixels) the cursor must be to an arrow
	constexpr float kMinGridSpacing = 10.0f;									// The finest grid lines are at least this far apart, in pixels

	constexpr ImU32 kAxisXColor = IM_COL32(220, 70, 70, 255);
	constexpr ImU32 kAxisYColor = IM_COL32(110, 200, 80, 255);
	constexpr ImU32 kFreeMoveColor = IM_COL32(90, 150, 240, 255);
	constexpr ImU32 kHandleHighlight = IM_COL32(250, 220, 80, 255);
	constexpr ImU32 kSelectionColor = IM_COL32(255, 160, 40, 255);
	constexpr ImU32 kColliderColor = IM_COL32(145, 244, 139, 230);				// Unity's collider green
	constexpr ImU32 kTriggerColor = IM_COL32(120, 200, 255, 200);
	constexpr ImU32 kMainCameraColor = IM_COL32(255, 255, 255, 200);
	constexpr ImU32 kOtherCameraColor = IM_COL32(160, 160, 160, 140);
	constexpr ImU32 kIconFill = IM_COL32(28, 28, 30, 210);
	constexpr ImU32 kIconOutline = IM_COL32(210, 210, 210, 255);

	/*-----------------------------------------------------------------------------------
	| --- ToScreen: Image pixels to ImGui screen coordinates (the image's top-left) --- |
	-----------------------------------------------------------------------------------*/
	ImVec2 ToScreen(const Vector2f& origin, const Vector2f& point)
	{
		return ImVec2(origin.x + point.x, origin.y + point.y);
	}

	/*---------------------------------------------------------------------------------------
	| --- ForEachGameObject: Visits a GameObject and everything under it, parents first --- |
	---------------------------------------------------------------------------------------*/
	template<typename Visitor>
	void ForEachGameObject(const GameObject& gameObject, Visitor& visit)
	{
		visit(gameObject);
		for (const auto& pChild : gameObject.GetChildren())
		{
			if (pChild)
				ForEachGameObject(*pChild, visit);
		}
	}

	/*--------------------------------------------------------------------------------
	| --- ForEachInScene: Visits every GameObject in a scene, in hierarchy order --- |
	--------------------------------------------------------------------------------*/
	template<typename Visitor>
	void ForEachInScene(const Scene& scene, Visitor visit)
	{
		for (const auto& pObject : scene.GetGameObjects())
		{
			if (pObject)
				ForEachGameObject(*pObject, visit);
		}
	}

	/*------------------------------------------------------------------------------------------
	| --- IsShown: Checks that a GameObject and its parents are active and none is leaving --- |
	------------------------------------------------------------------------------------------*/
	bool IsShown(const GameObject& gameObject)
	{
		return gameObject.IsActiveInHierarchy() && !gameObject.IsPendingDestroy();
	}

	/*-----------------------------------------------------------------------------
	| --- IsDrawnSprite: Checks that a sprite is drawn (active, with a shape) --- |
	-----------------------------------------------------------------------------*/
	bool IsDrawnSprite(const SpriteComponent& sprite)
	{
		return sprite.IsActive() && !sprite.IsPendingDestroy() && sprite.GetSprite() != nullptr;
	}

	/*-------------------------------------------------------------------------------------------------
	| --- HasDrawnSprite: Checks if a GameObject draws a sprite (if not, it gets an icon instead) --- |
	-------------------------------------------------------------------------------------------------*/
	bool HasDrawnSprite(const GameObject& gameObject)
	{
		for (const SpriteComponent* pSprite : gameObject.GetComponents<SpriteComponent>())
		{
			if (IsDrawnSprite(*pSprite))
				return true;
		}
		return false;
	}

	/*---------------------------------------------------------------------------------------------
	| --- HasUsableScale: Checks that both world scale axes are non-zero (else nothing shows, --- |
	| ---                 and world points can't be brought into its local space)             --- |
	---------------------------------------------------------------------------------------------*/
	bool HasUsableScale(const GameObject& gameObject)
	{
		const Vector2f& scale = gameObject.GetTransform().GetScale();
		return scale.x != 0.0f && scale.y != 0.0f;
	}

	/*---------------------------------------------------------------------------------------------------
	| --- SpriteWorldCorners: A sprite's four corners in world space (rotated and scaled), in order --- |
	---------------------------------------------------------------------------------------------------*/
	std::array<Vector2f, 4> SpriteWorldCorners(const SpriteComponent& sprite)
	{
		const RectFloat bounds = sprite.GetLocalBounds();
		const Transform& transform = sprite.GetOwner()->GetTransform();
		return {
			transform.TransformPoint(Vector2f{ bounds.Left(), bounds.m_y }),
			transform.TransformPoint(Vector2f{ bounds.Right(), bounds.m_y }),
			transform.TransformPoint(Vector2f{ bounds.Right(), bounds.m_y + bounds.m_height }),
			transform.TransformPoint(Vector2f{ bounds.Left(), bounds.m_y + bounds.m_height }) };
	}

	/*------------------------------------------------------------------------------------------------
	| --- ContainsLocalPoint: Checks if a point in the sprite's local space is on it (an ellipse --- |
	| ---                     for a Circle, the rectangle for every other shape)                 --- |
	------------------------------------------------------------------------------------------------*/
	bool ContainsLocalPoint(const SpriteComponent& sprite, const Vector2f& localPoint)
	{
		const RectFloat bounds = sprite.GetLocalBounds();
		if (bounds.m_width <= 0.0f || bounds.m_height <= 0.0f)
			return false;

		if (sprite.GetShapeType() == ShapeType::kCircle)
		{
			const float dx = (localPoint.x - (bounds.m_x + bounds.m_width * 0.5f)) / (bounds.m_width * 0.5f);
			const float dy = (localPoint.y - (bounds.m_y + bounds.m_height * 0.5f)) / (bounds.m_height * 0.5f);
			return dx * dx + dy * dy <= 1.0f;
		}

		return localPoint.x >= bounds.m_x && localPoint.x <= bounds.m_x + bounds.m_width
			&& localPoint.y >= bounds.m_y && localPoint.y <= bounds.m_y + bounds.m_height;
	}

	/*--------------------------------------------------------------------------
	| --- DistanceToSegment: The distance from a point to the segment a..b --- |
	--------------------------------------------------------------------------*/
	float DistanceToSegment(const Vector2f& point, const Vector2f& a, const Vector2f& b)
	{
		const Vector2f ab = b - a;
		const float lengthSquared = ab.SqrMagnitude();
		const float t = (lengthSquared > 0.0f) ? std::clamp(Vector2f::Dot(point - a, ab) / lengthSquared, 0.0f, 1.0f) : 0.0f;
		return Vector2f::Distance(point, a + ab * t);
	}

	/*------------------------------------------------------------------------------
	| --- ScreenBox: The rectangle between two points, as { min, max } corners --- |
	------------------------------------------------------------------------------*/
	std::array<Vector2f, 2> ScreenBox(const Vector2f& a, const Vector2f& b)
	{
		return { Vector2f{ std::min(a.x, b.x), std::min(a.y, b.y) }, Vector2f{ std::max(a.x, b.x), std::max(a.y, b.y) } };
	}

	/*---------------------------------------------------------------------------------------------
	| --- ColliderGizmosName: The name a ColliderGizmos value is saved as ("Off", "Selected") --- |
	---------------------------------------------------------------------------------------------*/
	const char* ColliderGizmosName(CaledonEditor::SceneViewPanel::ColliderGizmos value)
	{
		switch (value)
		{
		case CaledonEditor::SceneViewPanel::ColliderGizmos::Off:	return "Off";
		case CaledonEditor::SceneViewPanel::ColliderGizmos::All:	return "All";
		default:													return "Selected";
		}
	}
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*-----------------------------------------------------------------------------
| --- Constructor: Constructs the Scene view and reads its saved settings --- |
-----------------------------------------------------------------------------*/
CaledonEditor::SceneViewPanel::SceneViewPanel(SceneDocument& document, EditorSelection& selection, CaledonEngine::RenderingSubsystem& rendering)
	: m_document{ document }
	, m_selection{ selection }
	, m_rendering{ rendering }
	, m_camera{}
	, m_pTarget{ nullptr }
	, m_targetWidth{ 0 }
	, m_targetHeight{ 0 }
	, m_pCameraScene{ nullptr }
	, m_cameraScenePath{}
	, m_savedCameras(CaledonEngine::Json::object())								// Parentheses: braces would make a one-element JSON array
	, m_showGrid{ true }
	, m_showSelectionOutline{ true }
	, m_showCameraBounds{ true }
	, m_showIcons{ true }
	, m_colliderGizmos{ ColliderGizmos::Selected }
	, m_isSnapping{ false }
	, m_snapSize{ kDefaultSnapSize }
	, m_isFocused{ false }
	, m_action{ MouseAction::None }
	, m_panButton{ ImGuiMouseButton_Right }
	, m_hoveredHandle{ Handle::None }
	, m_activeHandle{ Handle::None }
	, m_pressPoint{}
	, m_mousePoint{}
	, m_dragStartWorld{}
	, m_gizmoStartWorld{}
	, m_moveEntries{}
	, m_sprites{}
{
	LoadSettings();
}

/*--------------------------------------------------------------------------------------------
| --- Destructor: Saves the settings (with the open scene's camera) for the next session --- |
--------------------------------------------------------------------------------------------*/
CaledonEditor::SceneViewPanel::~SceneViewPanel()
{
	SaveSettings();
}

/*---------------------------------------------------------------------------------------------------
| --- Draw: Draws the panel. A hidden panel (another tab in front, or collapsed) draws nothing, --- |
| ---       so the scene is only rendered while it can be seen. The input is handled before     --- |
| ---       the scene is rendered, so a pan or a move shows in the same frame                   --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::Draw(bool* pOpen)
{
	using namespace CaledonEngine;

	SyncCameraWithScene();

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	const bool isVisible = ImGui::Begin(kWindowName, pOpen, ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	ImGui::PopStyleVar();

	m_isFocused = isVisible && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
	if (!isVisible)
	{
		ImGui::End();
		return;
	}

	DrawMenuBar();

	const ImVec2 available = ImGui::GetContentRegionAvail();
	const int width = std::max(1, static_cast<int>(available.x));
	const int height = std::max(1, static_cast<int>(available.y));
	const ImVec2 imageMin = ImGui::GetCursorScreenPos();
	const ImVec2 imageMax(imageMin.x + static_cast<float>(width), imageMin.y + static_cast<float>(height));
	const Vector2f origin{ imageMin.x, imageMin.y };

	// The image's input catcher: it keeps the mouse (no window drag) while a button is held on it
	ImGui::InvisibleButton("##SceneViewport", ImVec2(static_cast<float>(width), static_cast<float>(height)),
		ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
	const bool isHovered = ImGui::IsItemHovered();

	const ImVec2 mouse = ImGui::GetIO().MousePos;
	m_mousePoint = Vector2f{ mouse.x - origin.x, mouse.y - origin.y };

	const RectFloat viewport{ 0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height) };
	Scene* pScene = m_document.GetScene();
	m_selection.Prune(pScene);
	if (pScene)
	{
		HandleInput(*pScene, viewport, isHovered);
	}

	EnsureTarget(width, height);
	const CameraView2D view = m_camera.MakeView(viewport);

	ImDrawList* pDrawList = ImGui::GetWindowDrawList();
	if (pScene && m_pTarget)
	{
		m_rendering.RenderView(*pScene, view, kBackgroundColor, m_pTarget.get());
		const ImTextureID textureId = static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(m_pTarget->GetNativeHandle()));
		pDrawList->AddImage(textureId, imageMin, imageMax);
	}
	else
	{
		pDrawList->AddRectFilled(imageMin, imageMax, IM_COL32(kBackgroundColor.r, kBackgroundColor.g, kBackgroundColor.b, 255));
	}

	if (pScene)
	{
		pDrawList->PushClipRect(imageMin, imageMax, true);
		DrawOverlays(*pDrawList, origin, *pScene, view);
		pDrawList->PopClipRect();
	}

	if (m_action == MouseAction::Pan)
	{
		ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
	}

	ImGui::End();
}

/*----------------------------------------------------------------------
| --- IsFocused: Checks if the panel had keyboard focus this frame --- |
----------------------------------------------------------------------*/
bool CaledonEditor::SceneViewPanel::IsFocused() const noexcept
{
	return m_isFocused;
}

/*----------------------------------------------
| --- GetCamera: Returns the view's camera --- |
----------------------------------------------*/
CaledonEditor::EditorCamera& CaledonEditor::SceneViewPanel::GetCamera() noexcept
{
	return m_camera;
}

/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*--------------------------------------------------------------------------------------------------
| --- LoadSettings: Reads the "sceneView" settings: the Gizmos menu, snapping, and the cameras --- |
| ---               (missing or bad values keep their defaults)                                --- |
--------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::LoadSettings()
{
	using CaledonEngine::Json;

	const Json settings = EditorSettings::Load(m_document.GetProject(), kSettingsSection);
	const auto readBool = [&settings](const char* key, bool& value)
		{
			if (settings.contains(key) && settings[key].is_boolean())
				value = settings[key].get<bool>();
		};

	readBool("grid", m_showGrid);
	readBool("selectionOutline", m_showSelectionOutline);
	readBool("cameraBounds", m_showCameraBounds);
	readBool("icons", m_showIcons);
	readBool("snap", m_isSnapping);

	if (settings.contains("colliders") && settings["colliders"].is_string())
	{
		const std::string colliders = settings["colliders"].get<std::string>();
		if (colliders == "Off")				m_colliderGizmos = ColliderGizmos::Off;
		else if (colliders == "All")		m_colliderGizmos = ColliderGizmos::All;
		else								m_colliderGizmos = ColliderGizmos::Selected;
	}

	if (settings.contains("snapSize") && settings["snapSize"].is_number())
	{
		const float snapSize = settings["snapSize"].get<float>();
		if (std::isfinite(snapSize) && snapSize > 0.0f)
			m_snapSize = std::clamp(snapSize, 0.001f, 1000.0f);
	}

	if (settings.contains("cameras") && settings["cameras"].is_object())
	{
		m_savedCameras = settings["cameras"];
	}
}

/*--------------------------------------------------------------------------------------------
| --- SaveSettings: Writes the "sceneView" settings, with the open scene's camera (an    --- |
| ---               untitled scene's camera isn't kept: it has no path to file it under) --- |
--------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::SaveSettings()
{
	using CaledonEngine::Json;

	if (!m_cameraScenePath.IsEmpty())
	{
		m_savedCameras[m_cameraScenePath.GetString()] = m_camera.ToJson();
	}

	Json settings = Json::object();
	settings["grid"] = m_showGrid;
	settings["selectionOutline"] = m_showSelectionOutline;
	settings["cameraBounds"] = m_showCameraBounds;
	settings["icons"] = m_showIcons;
	settings["colliders"] = ColliderGizmosName(m_colliderGizmos);
	settings["snap"] = m_isSnapping;
	settings["snapSize"] = m_snapSize;
	settings["cameras"] = m_savedCameras;
	EditorSettings::Save(m_document.GetProject(), kSettingsSection, std::move(settings));
}

/*------------------------------------------------------------------------------------------------
| --- SyncCameraWithScene: When another scene opens, files the old scene's camera and brings --- |
| ---                      back the new one's (or the default). The same scene under a new   --- |
| ---                      path (Save As, a rename) keeps its camera                         --- |
------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::SyncCameraWithScene()
{
	const CaledonEngine::Scene* pScene = m_document.GetScene();
	const CaledonEngine::AssetPath& path = m_document.GetPath();

	if (pScene == m_pCameraScene)
	{
		m_cameraScenePath = path;
		return;
	}

	const bool hadScene = (m_pCameraScene != nullptr);
	if (!m_cameraScenePath.IsEmpty())
	{
		m_savedCameras[m_cameraScenePath.GetString()] = m_camera.ToJson();
	}

	m_pCameraScene = pScene;
	m_cameraScenePath = path;
	m_camera.Reset();
	if (!path.IsEmpty() && m_savedCameras.contains(path.GetString()))
	{
		m_camera.FromJson(m_savedCameras[path.GetString()]);
	}

	m_action = MouseAction::None;
	m_activeHandle = Handle::None;
	m_moveEntries.clear();

	if (hadScene)
	{
		SaveSettings();
	}
}

/*----------------------------------------------------------------------------------------------
| --- EnsureTarget: Remakes the render target when the panel's size changes (at least 1x1) --- |
----------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::EnsureTarget(int width, int height)
{
	if (m_pTarget && width == m_targetWidth && height == m_targetHeight)
		return;

	CaledonEngine::Renderer* pRenderer = m_rendering.GetRenderer();
	m_pTarget = pRenderer ? pRenderer->CreateRenderTarget(width, height) : nullptr;
	m_targetWidth = width;
	m_targetHeight = height;
}

/*-----------------------------------------------------------------------------------------------
| --- DrawMenuBar: Draws the Gizmos menu (each overlay on or off) and the snapping controls --- |
-----------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::DrawMenuBar()
{
	if (!ImGui::BeginMenuBar())
		return;

	bool hasChanged = false;
	if (ImGui::BeginMenu("Gizmos"))
	{
		hasChanged |= ImGui::MenuItem("Grid", nullptr, &m_showGrid);
		hasChanged |= ImGui::MenuItem("Selection Outline", nullptr, &m_showSelectionOutline);
		hasChanged |= ImGui::MenuItem("Camera Bounds", nullptr, &m_showCameraBounds);
		hasChanged |= ImGui::MenuItem("Icons", nullptr, &m_showIcons);
		if (ImGui::BeginMenu("Colliders"))
		{
			for (const ColliderGizmos option : { ColliderGizmos::Off, ColliderGizmos::Selected, ColliderGizmos::All })
			{
				if (ImGui::MenuItem(ColliderGizmosName(option), nullptr, m_colliderGizmos == option))
				{
					m_colliderGizmos = option;
					hasChanged = true;
				}
			}
			ImGui::EndMenu();
		}
		ImGui::EndMenu();
	}

	hasChanged |= ImGui::Checkbox("Snap", &m_isSnapping);
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("Moves snap to a grid of this size (hold Ctrl to snap without it)");
	}
	ImGui::SetNextItemWidth(70.0f);
	ImGui::DragFloat("##SnapSize", &m_snapSize, 0.01f, 0.001f, 1000.0f, "%.3g", ImGuiSliderFlags_AlwaysClamp);
	hasChanged |= ImGui::IsItemDeactivatedAfterEdit();

	char zoomText[32];
	std::snprintf(zoomText, sizeof(zoomText), "%.0f%%", m_camera.GetZoom() * 100.0f);
	const float zoomWidth = ImGui::CalcTextSize(zoomText).x;
	ImGui::SameLine(ImGui::GetWindowWidth() - zoomWidth - ImGui::GetStyle().ItemSpacing.x * 2.0f);
	ImGui::TextDisabled("%s", zoomText);
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("Zoom (100%% = 100 pixels per unit). Wheel to zoom, middle or right drag to pan, F to frame the selection");
	}

	ImGui::EndMenuBar();

	if (hasChanged)
	{
		SaveSettings();
	}
}

/*-------------------------------------------------------------------------------------------------
| --- HandleInput: The keys while the panel is focused (F frames, Escape cancels), then the   --- |
| ---              mouse while it is over the image: the wheel zooms at the cursor, middle or --- |
| ---              right drag pans, and the left button picks, box-selects or drags the gizmo --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::HandleInput(const CaledonEngine::Scene& scene, const CaledonEngine::RectFloat& viewport, bool isHovered)
{
	using namespace CaledonEngine;

	const ImGuiIO& io = ImGui::GetIO();
	CameraView2D view = m_camera.MakeView(viewport);

	if (m_isFocused && !io.WantTextInput)
	{
		if (m_action == MouseAction::None && io.KeyMods == ImGuiMod_None && ImGui::IsKeyPressed(ImGuiKey_F, false))
		{
			FrameSelection(scene, viewport);
			view = m_camera.MakeView(viewport);
		}

		if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
		{
			if (m_action == MouseAction::Move)
				CancelMove(scene);
			if (m_action == MouseAction::Move || m_action == MouseAction::BoxSelect || m_action == MouseAction::Pending)
				m_action = MouseAction::None;
		}
	}

	if (isHovered && io.MouseWheel != 0.0f && m_action != MouseAction::Move)
	{
		m_camera.ZoomAt(m_mousePoint, viewport, io.MouseWheel);
		view = m_camera.MakeView(viewport);
	}

	if (m_action == MouseAction::None)
	{
		m_hoveredHandle = isHovered ? HitTestGizmo(scene, view) : Handle::None;
	}

	if (m_action == MouseAction::None && isHovered)
	{
		if (ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
		{
			m_action = MouseAction::Pan;
			m_panButton = ImGuiMouseButton_Middle;
		}
		else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
		{
			m_action = MouseAction::Pan;
			m_panButton = ImGuiMouseButton_Right;
		}
		else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
		{
			if (m_hoveredHandle != Handle::None)
			{
				BeginMove(scene, view, m_hoveredHandle);
			}
			else
			{
				m_action = MouseAction::Pending;
				m_pressPoint = m_mousePoint;
			}
		}
	}

	switch (m_action)
	{
	case MouseAction::Pan:
		if (ImGui::IsMouseDown(m_panButton))
			m_camera.Pan(Vector2f{ io.MouseDelta.x, io.MouseDelta.y });
		else
			m_action = MouseAction::None;
		break;

	case MouseAction::Pending:
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
		{
			FinishClick(scene, view);
			m_action = MouseAction::None;
		}
		else if (Vector2f::Distance(m_mousePoint, m_pressPoint) > kDragThreshold)
		{
			m_action = MouseAction::BoxSelect;
		}
		break;

	case MouseAction::BoxSelect:
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
		{
			FinishBoxSelect(scene, view);
			m_action = MouseAction::None;
		}
		break;

	case MouseAction::Move:
		UpdateMove(scene, view);
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
		{
			EndMove(scene);
			m_action = MouseAction::None;
		}
		break;

	case MouseAction::None:
	default:
		break;
	}
}

/*---------------------------------------------------------------------------------------------
| --- FinishClick: Selects the top-most object under the cursor (nothing there clears the --- |
| ---              selection). Ctrl or Shift toggles it instead, keeping the rest         --- |
---------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::FinishClick(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view)
{
	const ImGuiIO& io = ImGui::GetIO();
	const std::uint64_t id = Pick(scene, view);

	if (io.KeyCtrl || io.KeyShift)
	{
		if (id != 0)
			m_selection.Toggle(id);
	}
	else if (id != 0)
	{
		m_selection.Select(id);
	}
	else
	{
		m_selection.Clear();
	}
}

/*--------------------------------------------------------------------------------------------------
| --- FinishBoxSelect: Selects every object the box touches (replacing the selection, or added --- |
| ---                  to it with Ctrl or Shift)                                               --- |
--------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::FinishBoxSelect(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view)
{
	const ImGuiIO& io = ImGui::GetIO();
	const std::vector<std::uint64_t> found = FindInBox(scene, view);

	if (io.KeyCtrl || io.KeyShift)
	{
		std::vector<std::uint64_t> merged = m_selection.GetIDs();
		for (const std::uint64_t id : found)
		{
			if (std::find(merged.begin(), merged.end(), id) == merged.end())
				merged.push_back(id);
		}
		m_selection.Set(merged);
	}
	else if (found.empty())
	{
		m_selection.Clear();
	}
	else
	{
		m_selection.Set(found);
	}
}

/*-------------------------------------------------------------------------------------------------
| --- BeginMove: Remembers where the gizmo, the cursor and every top-most selected object (no --- |
| ---            selected parent, so nothing moves twice) started                             --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::BeginMove(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view, Handle handle)
{
	const CaledonEngine::GameObject* pGizmoObject = FindGizmoObject(scene);
	if (!pGizmoObject)
		return;

	m_moveEntries.clear();
	for (const CaledonEngine::GameObject* pObject : m_selection.GetTopMost(scene))
	{
		if (pObject->IsPendingDestroy())
			continue;

		const CaledonEngine::Transform& transform = pObject->GetTransform();
		m_moveEntries.push_back(MoveEntry{ pObject->GetID(), transform.GetPosition(), transform.GetLocalPosition() });
	}

	if (m_moveEntries.empty())
		return;

	m_gizmoStartWorld = pGizmoObject->GetTransform().GetPosition();
	m_dragStartWorld = view.ScreenToWorldPoint(m_mousePoint);
	m_activeHandle = handle;
	m_action = MouseAction::Move;
}

/*------------------------------------------------------------------------------------------------
| --- UpdateMove: Moves every object by how far the cursor has moved in the world, along the --- |
| ---             dragged arrow's axis (or freely). With snapping (the Snap toggle, or Ctrl  --- |
| ---             held) the gizmo's position lands on the snapping grid and the rest follow  --- |
------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::UpdateMove(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view)
{
	using namespace CaledonEngine;

	Vector2f delta = view.ScreenToWorldPoint(m_mousePoint) - m_dragStartWorld;
	if (m_activeHandle == Handle::MoveX)	delta.y = 0.0f;
	if (m_activeHandle == Handle::MoveY)	delta.x = 0.0f;

	const bool isSnapping = (m_isSnapping || ImGui::GetIO().KeyCtrl) && m_snapSize > 0.0f;
	if (isSnapping)
	{
		Vector2f target = m_gizmoStartWorld + delta;
		if (m_activeHandle != Handle::MoveY)	target.x = std::round(target.x / m_snapSize) * m_snapSize;
		if (m_activeHandle != Handle::MoveX)	target.y = std::round(target.y / m_snapSize) * m_snapSize;
		delta = target - m_gizmoStartWorld;
	}

	for (const MoveEntry& entry : m_moveEntries)
	{
		if (GameObject* pObject = scene.FindGameObject(entry.id))
		{
			pObject->GetTransform().SetPosition(entry.startWorld + delta);
		}
	}
}

/*-------------------------------------------------------------------------------------------------
| --- EndMove: Records the finished move as one undo step ("Move"): a Position change on each --- |
| ---          object that moved, already applied (Ctrl+Z puts every one back)                --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::EndMove(const CaledonEngine::Scene& scene)
{
	auto pCommand = std::make_unique<CompoundCommand>("Move");
	for (const MoveEntry& entry : m_moveEntries)
	{
		CaledonEngine::GameObject* pObject = scene.FindGameObject(entry.id);
		if (!pObject)
			continue;

		const CaledonEngine::Transform& transform = pObject->GetTransform();
		const CaledonEngine::Vector2f newLocal = transform.GetLocalPosition();
		if (newLocal != entry.startLocal)
		{
			pCommand->Add(std::make_unique<PropertyCommand>(ComponentRef::Of(transform), "Position", entry.startLocal, newLocal));
		}
	}

	if (!pCommand->IsEmpty())
	{
		m_document.PushApplied(std::move(pCommand));
	}

	m_moveEntries.clear();
	m_activeHandle = Handle::None;
}

/*------------------------------------------------------------------------
| --- CancelMove: Puts every moved object back where it was (Escape) --- |
------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::CancelMove(const CaledonEngine::Scene& scene)
{
	for (const MoveEntry& entry : m_moveEntries)
	{
		if (CaledonEngine::GameObject* pObject = scene.FindGameObject(entry.id))
		{
			pObject->GetTransform().SetLocalPosition(entry.startLocal);
		}
	}

	m_moveEntries.clear();
	m_activeHandle = Handle::None;
}

/*-----------------------------------------------------------------------------------------------------
| --- FrameSelection: Centers and zooms on the selected objects (F): their drawn sprites' rotated --- |
| ---                 corners and their positions. Nothing selected leaves the view alone         --- |
-----------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::FrameSelection(const CaledonEngine::Scene& scene, const CaledonEngine::RectFloat& viewport)
{
	using namespace CaledonEngine;

	bool hasPoint = false;
	Vector2f worldMin;
	Vector2f worldMax;
	const auto include = [&](const Vector2f& point)
		{
			worldMin = hasPoint ? Vector2f{ std::min(worldMin.x, point.x), std::min(worldMin.y, point.y) } : point;
			worldMax = hasPoint ? Vector2f{ std::max(worldMax.x, point.x), std::max(worldMax.y, point.y) } : point;
			hasPoint = true;
		};

	for (const GameObject* pObject : m_selection.GetObjects(scene))
	{
		include(pObject->GetTransform().GetPosition());
		if (!IsShown(*pObject) || !HasUsableScale(*pObject))
			continue;

		for (const SpriteComponent* pSprite : pObject->GetComponents<SpriteComponent>())
		{
			if (!IsDrawnSprite(*pSprite))
				continue;

			for (const Vector2f& corner : SpriteWorldCorners(*pSprite))
			{
				include(corner);
			}
		}
	}

	if (hasPoint)
	{
		m_camera.Frame(worldMin, worldMax, viewport);
	}
}

/*------------------------------------------------------------------------------------------------
| --- FindGizmoObject: Returns the object the Move gizmo sits on: the most recently selected --- |
| ---                  object if it has no selected parent, otherwise the first top-most one --- |
------------------------------------------------------------------------------------------------*/
CaledonEngine::GameObject* CaledonEditor::SceneViewPanel::FindGizmoObject(const CaledonEngine::Scene& scene) const
{
	const std::vector<CaledonEngine::GameObject*> topMost = m_selection.GetTopMost(scene);
	if (topMost.empty())
		return nullptr;

	const std::uint64_t primary = m_selection.GetPrimary();
	for (CaledonEngine::GameObject* pObject : topMost)
	{
		if (pObject->GetID() == primary)
			return pObject;
	}
	return topMost.front();
}

/*--------------------------------------------------------------------------------------------------
| --- HitTestGizmo: Returns the gizmo part under the cursor: the center square first, then the --- |
| ---               arrows (their shaft and head)                                              --- |
--------------------------------------------------------------------------------------------------*/
CaledonEditor::SceneViewPanel::Handle CaledonEditor::SceneViewPanel::HitTestGizmo(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const
{
	using namespace CaledonEngine;

	const GameObject* pGizmoObject = FindGizmoObject(scene);
	if (!pGizmoObject)
		return Handle::None;

	const Vector2f center = view.WorldToScreenPoint(pGizmoObject->GetTransform().GetPosition());
	const Vector2f& mouse = m_mousePoint;

	if (std::abs(mouse.x - center.x) <= kGizmoCenterHalfSize && std::abs(mouse.y - center.y) <= kGizmoCenterHalfSize)
		return Handle::MoveFree;

	const float reach = kGizmoLength + kGizmoHeadLength;
	if (DistanceToSegment(mouse, center, center + Vector2f{ reach, 0.0f }) <= kGizmoHitDistance)
		return Handle::MoveX;
	if (DistanceToSegment(mouse, center, center + Vector2f{ 0.0f, -reach }) <= kGizmoHitDistance)
		return Handle::MoveY;

	return Handle::None;
}

/*-------------------------------------------------------------------------------------------------
| --- Pick: Returns the top-most object under the cursor (0 = none). Icons are drawn over     --- |
| ---       everything, so they are tried first; then the sprites from the last drawn back    --- |
| ---       (the highest layer first, then the latest in the hierarchy). A sprite is hit in   --- |
| ---       its own local space (Transform::InverseTransformPoint), so rotation and scale fit --- |
-------------------------------------------------------------------------------------------------*/
std::uint64_t CaledonEditor::SceneViewPanel::Pick(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view)
{
	using namespace CaledonEngine;

	if (m_showIcons)
	{
		std::vector<const GameObject*> iconObjects;
		ForEachInScene(scene, [&iconObjects](const GameObject& gameObject)
			{
				if (IsShown(gameObject) && !HasDrawnSprite(gameObject))
					iconObjects.push_back(&gameObject);
			});

		for (auto it = iconObjects.rbegin(); it != iconObjects.rend(); ++it)
		{
			const Vector2f center = view.WorldToScreenPoint((*it)->GetTransform().GetPosition());
			if (Vector2f::Distance(center, m_mousePoint) <= kIconRadius + 2.0f)
				return (*it)->GetID();
		}
	}

	const Vector2f worldPoint = view.ScreenToWorldPoint(m_mousePoint);
	RenderingSubsystem::GatherSprites(scene, m_sprites);
	for (auto it = m_sprites.rbegin(); it != m_sprites.rend(); ++it)
	{
		const SpriteComponent& sprite = **it;
		const GameObject* pOwner = sprite.GetOwner();
		if (!pOwner || !HasUsableScale(*pOwner))
			continue;

		if (ContainsLocalPoint(sprite, pOwner->GetTransform().InverseTransformPoint(worldPoint)))
			return pOwner->GetID();
	}

	return 0;
}

/*---------------------------------------------------------------------------------------------------
| --- FindInBox: Returns the objects the selection box touches: a sprite whose rotated corners' --- |
| ---            bounding box overlaps it, or an icon that overlaps it                          --- |
---------------------------------------------------------------------------------------------------*/
std::vector<std::uint64_t> CaledonEditor::SceneViewPanel::FindInBox(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view)
{
	using namespace CaledonEngine;

	const std::array<Vector2f, 2> box = ScreenBox(m_pressPoint, m_mousePoint);
	std::vector<std::uint64_t> found;
	const auto add = [&found](std::uint64_t id)
		{
			if (std::find(found.begin(), found.end(), id) == found.end())
				found.push_back(id);
		};

	RenderingSubsystem::GatherSprites(scene, m_sprites);
	for (const SpriteComponent* pSprite : m_sprites)
	{
		const GameObject* pOwner = pSprite->GetOwner();
		if (!pOwner || !HasUsableScale(*pOwner))
			continue;

		Vector2f spriteMin{ 0.0f, 0.0f };
		Vector2f spriteMax{ 0.0f, 0.0f };
		bool isFirst = true;
		for (const Vector2f& corner : SpriteWorldCorners(*pSprite))
		{
			const Vector2f point = view.WorldToScreenPoint(corner);
			spriteMin = isFirst ? point : Vector2f{ std::min(spriteMin.x, point.x), std::min(spriteMin.y, point.y) };
			spriteMax = isFirst ? point : Vector2f{ std::max(spriteMax.x, point.x), std::max(spriteMax.y, point.y) };
			isFirst = false;
		}

		if (spriteMax.x >= box[0].x && spriteMin.x <= box[1].x && spriteMax.y >= box[0].y && spriteMin.y <= box[1].y)
			add(pOwner->GetID());
	}

	if (m_showIcons)
	{
		ForEachInScene(scene, [&](const GameObject& gameObject)
			{
				if (!IsShown(gameObject) || HasDrawnSprite(gameObject))
					return;

				const Vector2f center = view.WorldToScreenPoint(gameObject.GetTransform().GetPosition());
				if (center.x + kIconRadius >= box[0].x && center.x - kIconRadius <= box[1].x && center.y + kIconRadius >= box[0].y && center.y - kIconRadius <= box[1].y)
					add(gameObject.GetID());
			});
	}

	return found;
}

/*----------------------------------------------------------------------------------------------
| --- DrawOverlays: Draws the overlays over the image, back to front: the grid, the camera --- |
| ---               bounds, the colliders, the selection, the icons, the gizmo and the box --- |
----------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::DrawOverlays(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view)
{
	if (m_showGrid)									DrawGrid(drawList, origin, view);
	if (m_showCameraBounds)							DrawCameraBounds(drawList, origin, scene, view);
	if (m_colliderGizmos != ColliderGizmos::Off)	DrawColliders(drawList, origin, scene, view);
	if (m_showSelectionOutline)						DrawSelection(drawList, origin, scene, view);
	if (m_showIcons)								DrawIcons(drawList, origin, scene, view);
	DrawGizmo(drawList, origin, scene, view);
	if (m_action == MouseAction::BoxSelect)			DrawSelectionBox(drawList, origin);
}

/*---------------------------------------------------------------------------------------------------
| --- DrawGrid: Draws a grid that adapts to the zoom: the finest lines are a power of ten units --- |
| ---           apart (at least kMinGridSpacing pixels) and fade in as they spread; every tenth --- |
| ---           line is brighter, and the world's axes are red (x) and green (y)                --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::DrawGrid(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::CameraView2D& view) const
{
	using namespace CaledonEngine;

	const float pixelsPerUnit = view.GetPixelsPerUnit();
	const float step = std::pow(10.0f, std::ceil(std::log10(kMinGridSpacing / pixelsPerUnit)));
	const float spacing = step * pixelsPerUnit;
	const float fade = std::clamp((spacing - kMinGridSpacing) / (kMinGridSpacing * 4.0f), 0.0f, 1.0f);
	const ImU32 minorColor = IM_COL32(255, 255, 255, static_cast<int>(10.0f + 25.0f * fade));
	const ImU32 majorColor = IM_COL32(255, 255, 255, 55);

	const RectFloat& viewport = view.GetViewport();
	const Vector2f worldMin = view.GetWorldMin();
	const Vector2f worldMax = view.GetWorldMax();

	const long long firstX = static_cast<long long>(std::floor(worldMin.x / step));
	const long long lastX = static_cast<long long>(std::ceil(worldMax.x / step));
	for (long long i = firstX; i <= lastX; ++i)
	{
		const float x = view.WorldToScreenPoint(Vector2f{ static_cast<float>(i) * step, 0.0f }).x;
		const ImU32 color = (i == 0) ? kAxisYColor : ((i % 10 == 0) ? majorColor : minorColor);
		drawList.AddLine(ToScreen(origin, { x, viewport.Top() }), ToScreen(origin, { x, viewport.Bottom() }), color, (i == 0) ? 1.5f : 1.0f);
	}

	const long long firstY = static_cast<long long>(std::floor(worldMin.y / step));
	const long long lastY = static_cast<long long>(std::ceil(worldMax.y / step));
	for (long long i = firstY; i <= lastY; ++i)
	{
		const float y = view.WorldToScreenPoint(Vector2f{ 0.0f, static_cast<float>(i) * step }).y;
		const ImU32 color = (i == 0) ? kAxisXColor : ((i % 10 == 0) ? majorColor : minorColor);
		drawList.AddLine(ToScreen(origin, { viewport.Left(), y }), ToScreen(origin, { viewport.Right(), y }), color, (i == 0) ? 1.5f : 1.0f);
	}
}

/*-------------------------------------------------------------------------------------------------
| --- DrawCameraBounds: Draws what each active Camera2D sees: 2 x its orthographic size tall, --- |
| ---                   the reference aspect wide. The main camera is white, the others grey  --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::DrawCameraBounds(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const
{
	using namespace CaledonEngine;

	const Camera2D* pMain = Camera2D::FindMain(scene);
	const float aspect = m_rendering.GetReferenceAspect();

	ForEachInScene(scene, [&](const GameObject& gameObject)
		{
			for (const Camera2D* pCamera : gameObject.GetComponents<Camera2D>())
			{
				if (!pCamera->CanRender())
					continue;

				const Vector2f half = pCamera->GetViewSize(aspect) * 0.5f;
				const Vector2f center = pCamera->GetPosition();
				const Vector2f topLeft = view.WorldToScreenPoint(Vector2f{ center.x - half.x, center.y + half.y });
				const Vector2f bottomRight = view.WorldToScreenPoint(Vector2f{ center.x + half.x, center.y - half.y });
				drawList.AddRect(ToScreen(origin, topLeft), ToScreen(origin, bottomRight), (pCamera == pMain) ? kMainCameraColor : kOtherCameraColor, 0.0f, 0, 1.5f);
			}
		});
}

/*--------------------------------------------------------------------------------------------------
| --- DrawColliders: Draws the world-space shapes of the colliders (Collider2D::GetShapes, the --- |
| ---                same geometry the physics uses): every active one, or only the selected   --- |
| ---                objects'. Triggers are blue                                               --- |
--------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::DrawColliders(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const
{
	using namespace CaledonEngine;

	const float pixelsPerUnit = view.GetPixelsPerUnit();
	const auto toScreen = [&](const Vector2f& world) { return ToScreen(origin, view.WorldToScreenPoint(world)); };

	const auto drawObject = [&](const GameObject& gameObject)
		{
			if (!IsShown(gameObject))
				return;

			for (const Collider2D* pCollider : gameObject.GetComponents<Collider2D>())
			{
				if (!pCollider->IsActive() || pCollider->IsPendingDestroy())
					continue;

				const ImU32 color = pCollider->IsTrigger() ? kTriggerColor : kColliderColor;
				PhysicsShapeGroup2D shapes;
				pCollider->GetShapes(shapes);

				for (int i = 0; i < shapes.GetShapeCount(); ++i)
				{
					const PhysicsShape2D* pShape = shapes.GetShape(i);
					const std::span<const Vector2f> vertices = shapes.GetShapeVertices(i);
					if (!pShape || vertices.empty())
						continue;

					const float radius = pShape->radius * pixelsPerUnit;
					switch (pShape->shapeType)
					{
					case PhysicsShapeType2D::Circle:
						drawList.AddCircle(toScreen(vertices[0]), radius, color, 0, 1.5f);
						break;

					case PhysicsShapeType2D::Capsule:
					{
						if (vertices.size() < 2)
							break;

						const ImVec2 a = toScreen(vertices[0]);
						const ImVec2 b = toScreen(vertices[1]);
						const Vector2f along = Vector2f{ b.x - a.x, b.y - a.y }.Normalized();
						const ImVec2 side(-along.y * radius, along.x * radius);
						drawList.AddCircle(a, radius, color, 0, 1.5f);
						drawList.AddCircle(b, radius, color, 0, 1.5f);
						drawList.AddLine(ImVec2(a.x + side.x, a.y + side.y), ImVec2(b.x + side.x, b.y + side.y), color, 1.5f);
						drawList.AddLine(ImVec2(a.x - side.x, a.y - side.y), ImVec2(b.x - side.x, b.y - side.y), color, 1.5f);
						break;
					}

					case PhysicsShapeType2D::Polygon:
					case PhysicsShapeType2D::Edges:
					{
						std::vector<ImVec2> points;
						points.reserve(vertices.size());
						for (const Vector2f& vertex : vertices)
						{
							points.push_back(toScreen(vertex));
						}
						const ImDrawFlags flags = (pShape->shapeType == PhysicsShapeType2D::Polygon) ? ImDrawFlags_Closed : ImDrawFlags_None;
						drawList.AddPolyline(points.data(), static_cast<int>(points.size()), color, flags, 1.5f);
						break;
					}
					}
				}
			}
		};

	if (m_colliderGizmos == ColliderGizmos::All)
	{
		ForEachInScene(scene, drawObject);
		return;
	}

	for (const GameObject* pObject : m_selection.GetObjects(scene))
	{
		drawObject(*pObject);
	}
}

/*----------------------------------------------------------------------------------------------
| --- DrawSelection: Draws an outline around each selected object's drawn sprites (their   --- |
| ---                rotated, scaled rectangles) and a dot at each selected object's pivot --- |
----------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::DrawSelection(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const
{
	using namespace CaledonEngine;

	for (const GameObject* pObject : m_selection.GetObjects(scene))
	{
		if (!IsShown(*pObject))
			continue;

		if (HasUsableScale(*pObject))
		{
			for (const SpriteComponent* pSprite : pObject->GetComponents<SpriteComponent>())
			{
				if (!IsDrawnSprite(*pSprite))
					continue;

				std::array<ImVec2, 4> points;
				const std::array<Vector2f, 4> corners = SpriteWorldCorners(*pSprite);
				for (std::size_t i = 0; i < corners.size(); ++i)
				{
					points[i] = ToScreen(origin, view.WorldToScreenPoint(corners[i]));
				}
				drawList.AddPolyline(points.data(), static_cast<int>(points.size()), kSelectionColor, ImDrawFlags_Closed, 1.5f);
			}
		}

		const ImVec2 pivot = ToScreen(origin, view.WorldToScreenPoint(pObject->GetTransform().GetPosition()));
		drawList.AddCircleFilled(pivot, 3.0f, kSelectionColor);
	}
}

/*--------------------------------------------------------------------------------------------------
| --- DrawIcons: Draws a round icon at each shown object that has no drawn sprite (an empty, a --- |
| ---            camera), so it can be seen and clicked. A camera's icon has a camera in it    --- |
--------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::DrawIcons(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const
{
	using namespace CaledonEngine;

	ForEachInScene(scene, [&](const GameObject& gameObject)
		{
			if (!IsShown(gameObject) || HasDrawnSprite(gameObject))
				return;

			const ImVec2 center = ToScreen(origin, view.WorldToScreenPoint(gameObject.GetTransform().GetPosition()));
			const ImU32 outline = m_selection.Contains(gameObject.GetID()) ? kSelectionColor : kIconOutline;
			drawList.AddCircleFilled(center, kIconRadius, kIconFill);
			drawList.AddCircle(center, kIconRadius, outline, 0, 1.5f);

			if (gameObject.GetComponent<Camera2D>() != nullptr)
			{
				// A body and a lens
				drawList.AddRectFilled(ImVec2(center.x - 4.5f, center.y - 2.5f), ImVec2(center.x + 1.5f, center.y + 2.5f), outline);
				drawList.AddTriangleFilled(ImVec2(center.x + 1.5f, center.y), ImVec2(center.x + 5.0f, center.y - 3.0f), ImVec2(center.x + 5.0f, center.y + 3.0f), outline);
			}
			else
			{
				drawList.AddCircleFilled(center, 2.5f, outline);
			}
		});
}

/*-------------------------------------------------------------------------------------------------
| --- DrawGizmo: Draws the Move gizmo on the gizmo object: a red arrow along world x, a green --- |
| ---            arrow along world y and a blue square for moving freely. The part under the  --- |
| ---            cursor, or being dragged, is yellow                                          --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::DrawGizmo(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const
{
	using namespace CaledonEngine;

	const GameObject* pGizmoObject = FindGizmoObject(scene);
	if (!pGizmoObject)
		return;

	const Handle highlighted = (m_action == MouseAction::Move) ? m_activeHandle : m_hoveredHandle;
	const auto colorFor = [highlighted](Handle handle, ImU32 color) { return (handle == highlighted) ? kHandleHighlight : color; };

	const ImVec2 center = ToScreen(origin, view.WorldToScreenPoint(pGizmoObject->GetTransform().GetPosition()));

	const ImU32 xColor = colorFor(Handle::MoveX, kAxisXColor);
	const ImVec2 xEnd(center.x + kGizmoLength, center.y);
	drawList.AddLine(center, xEnd, xColor, 2.5f);
	drawList.AddTriangleFilled(ImVec2(xEnd.x + kGizmoHeadLength, xEnd.y), ImVec2(xEnd.x, xEnd.y - kGizmoHeadWidth), ImVec2(xEnd.x, xEnd.y + kGizmoHeadWidth), xColor);

	const ImU32 yColor = colorFor(Handle::MoveY, kAxisYColor);
	const ImVec2 yEnd(center.x, center.y - kGizmoLength);
	drawList.AddLine(center, yEnd, yColor, 2.5f);
	drawList.AddTriangleFilled(ImVec2(yEnd.x, yEnd.y - kGizmoHeadLength), ImVec2(yEnd.x + kGizmoHeadWidth, yEnd.y), ImVec2(yEnd.x - kGizmoHeadWidth, yEnd.y), yColor);

	const ImU32 freeColor = colorFor(Handle::MoveFree, kFreeMoveColor);
	const ImVec2 squareMin(center.x - kGizmoCenterHalfSize, center.y - kGizmoCenterHalfSize);
	const ImVec2 squareMax(center.x + kGizmoCenterHalfSize, center.y + kGizmoCenterHalfSize);
	drawList.AddRectFilled(squareMin, squareMax, (freeColor & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 90));
	drawList.AddRect(squareMin, squareMax, freeColor, 0.0f, 0, 1.5f);
}

/*--------------------------------------------------------------------------------
| --- DrawSelectionBox: Draws the box while box-selecting (a blue rectangle) --- |
--------------------------------------------------------------------------------*/
void CaledonEditor::SceneViewPanel::DrawSelectionBox(ImDrawList& drawList, const CaledonEngine::Vector2f& origin) const
{
	const std::array<CaledonEngine::Vector2f, 2> box = ScreenBox(m_pressPoint, m_mousePoint);
	drawList.AddRectFilled(ToScreen(origin, box[0]), ToScreen(origin, box[1]), IM_COL32(90, 150, 240, 40));
	drawList.AddRect(ToScreen(origin, box[0]), ToScreen(origin, box[1]), IM_COL32(90, 150, 240, 200));
}
