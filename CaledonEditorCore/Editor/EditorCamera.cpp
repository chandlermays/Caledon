/*------------------------------
| File: EditorCamera.cpp
| Author: Chandler Mays
------------------------------*/
#include "EditorCamera.h"

#include <algorithm>
#include <cmath>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*----------------------------------------------------------------------
| --- Constructor: Constructs the EditorCamera with default values --- |
----------------------------------------------------------------------*/
CaledonEditor::EditorCamera::EditorCamera()
	: m_center{ 0.0f, 0.0f }
	, m_zoom{ 1.0f }
{ }

/*-----------------------------------------------------
| --- Reset: Restores the default center and zoom --- |
-----------------------------------------------------*/
void CaledonEditor::EditorCamera::Reset()
{
	m_center = CaledonEngine::Vector2f{ 0.0f, 0.0f };
	m_zoom = 1.0f;
}

/*----------------------------------------------------------------
| --- MakeView: Builds a CameraView2D for the given viewport --- |
----------------------------------------------------------------*/
CaledonEngine::CameraView2D CaledonEditor::EditorCamera::MakeView(const CaledonEngine::RectFloat& viewport) const
{
	return CaledonEngine::CameraView2D{ m_center, GetPixelsPerUnit(), viewport };
}

/*-------------------------------------------------------
| --- Pan: Moves the camera by a screen-space delta --- |
-------------------------------------------------------*/
void CaledonEditor::EditorCamera::Pan(const CaledonEngine::Vector2f& screenDelta)
{
	const float pixelsPerUnit = GetPixelsPerUnit();
	m_center.x -= screenDelta.x / pixelsPerUnit;
	m_center.y += screenDelta.y / pixelsPerUnit;
}

/*----------------------------------------------------------------------------
| --- ZoomAt: Zooms while keeping the world point under the cursor fixed --- |
----------------------------------------------------------------------------*/
void CaledonEditor::EditorCamera::ZoomAt(const CaledonEngine::Vector2f& screenPoint, const CaledonEngine::RectFloat& viewport, float wheelSteps)
{
	const CaledonEngine::Vector2f before = MakeView(viewport).ScreenToWorldPoint(screenPoint);
	SetZoom(m_zoom * std::pow(kZoomStep, wheelSteps));
	const CaledonEngine::Vector2f after = MakeView(viewport).ScreenToWorldPoint(screenPoint);
	m_center += before - after;
}

/*---------------------------------------------------------------------------------------
| --- Frame: Centers and zooms the camera to fit world-space bounds in the viewport --- |
---------------------------------------------------------------------------------------*/
void CaledonEditor::EditorCamera::Frame(const CaledonEngine::Vector2f& worldMin, const CaledonEngine::Vector2f& worldMax, const CaledonEngine::RectFloat& viewport)
{
	m_center = (worldMin + worldMax) * 0.5f;

	const float width = std::max(worldMax.x - worldMin.x, kMinFrameSize) * kFrameMargin;
	const float height = std::max(worldMax.y - worldMin.y, kMinFrameSize) * kFrameMargin;
	if (viewport.m_width <= 0.0f || viewport.m_height <= 0.0f)
		return;

	const float pixelsPerUnit = std::min(viewport.m_width / width, viewport.m_height / height);
	SetZoom(pixelsPerUnit / kBasePixelsPerUnit);
}

/*------------------------------------------------------------
| --- GetCenter: Returns the camera's world-space center --- |
------------------------------------------------------------*/
const CaledonEngine::Vector2f& CaledonEditor::EditorCamera::GetCenter() const noexcept
{
	return m_center;
}

/*---------------------------------------------------------
| --- SetCenter: Sets the camera's world-space center --- |
---------------------------------------------------------*/
void CaledonEditor::EditorCamera::SetCenter(const CaledonEngine::Vector2f& center)
{
	m_center = center;
}

/*------------------------------------------------------
| --- GetZoom: Returns the current zoom multiplier --- |
------------------------------------------------------*/
float CaledonEditor::EditorCamera::GetZoom() const noexcept
{
	return m_zoom;
}

/*-------------------------------------------------------------------------------
| --- SetZoom: Sets the zoom, clamped to limits, or resets it if non-finite --- |
-------------------------------------------------------------------------------*/
void CaledonEditor::EditorCamera::SetZoom(float zoom)
{
	m_zoom = std::isfinite(zoom) ? std::clamp(zoom, kMinZoom, kMaxZoom) : 1.0f;
}

/*------------------------------------------------------------------------------------
| --- GetPixelsPerUnit: Returns screen pixels per world unit at the current zoom --- |
------------------------------------------------------------------------------------*/
float CaledonEditor::EditorCamera::GetPixelsPerUnit() const noexcept
{
	return kBasePixelsPerUnit * m_zoom;
}

/*--------------------------------------------------------
| --- ToJson: Serializes the center and zoom to JSON --- |
--------------------------------------------------------*/
CaledonEngine::Json CaledonEditor::EditorCamera::ToJson() const
{
	CaledonEngine::Json json = CaledonEngine::Json::object();
	json["center"] = CaledonEngine::Json::array({ m_center.x, m_center.y });
	json["zoom"] = m_zoom;
	return json;
}

/*------------------------------------------------------------------------------------------
| --- FromJson: Loads the center and zoom from JSON, keeping defaults for invalid data --- |
------------------------------------------------------------------------------------------*/
void CaledonEditor::EditorCamera::FromJson(const CaledonEngine::Json& json)
{
	Reset();
	if (!json.is_object())
		return;

	if (json.contains("center"))
	{
		const CaledonEngine::Json& center = json["center"];
		if (center.is_array() && center.size() == 2 && center[0].is_number() && center[1].is_number())
		{
			const float x = center[0].get<float>();
			const float y = center[1].get<float>();
			if (std::isfinite(x) && std::isfinite(y))
				m_center = CaledonEngine::Vector2f{ x, y };
		}
	}

	if (json.contains("zoom") && json["zoom"].is_number())
	{
		SetZoom(json["zoom"].get<float>());
	}
}