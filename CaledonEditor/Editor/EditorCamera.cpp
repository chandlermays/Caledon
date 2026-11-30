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
/*--------------------------------------------------------------------------
| --- Constructor: Constructs the EditorCamera at the origin at zoom 1 --- |
--------------------------------------------------------------------------*/
CaledonEditor::EditorCamera::EditorCamera()
	: m_center{ 0.0f, 0.0f }
	, m_zoom{ 1.0f }
{
}

/*----------------------------------------------
| --- Reset: Looks at the origin at zoom 1 --- |
----------------------------------------------*/
void CaledonEditor::EditorCamera::Reset()
{
	m_center = CaledonEngine::Vector2f{ 0.0f, 0.0f };
	m_zoom = 1.0f;
}

/*------------------------------------------------------------------------------------
| --- MakeView: Returns the view drawn into a viewport (in render target pixels) --- |
------------------------------------------------------------------------------------*/
CaledonEngine::CameraView2D CaledonEditor::EditorCamera::MakeView(const CaledonEngine::RectFloat& viewport) const
{
	return CaledonEngine::CameraView2D{ m_center, GetPixelsPerUnit(), viewport };
}

/*-----------------------------------------------------------------------------------------------
| --- Pan: Moves the view with a mouse drag (in screen pixels, +y down), so the world point --- |
| ---      under the cursor stays under it                                                  --- |
-----------------------------------------------------------------------------------------------*/
void CaledonEditor::EditorCamera::Pan(const CaledonEngine::Vector2f& screenDelta)
{
	const float pixelsPerUnit = GetPixelsPerUnit();
	m_center.x -= screenDelta.x / pixelsPerUnit;
	m_center.y += screenDelta.y / pixelsPerUnit;
}

/*---------------------------------------------------------------------------------------------------
| --- ZoomAt: Zooms by wheel notches (positive = in), keeping the world point under screenPoint --- |
| ---         still: the point is found before and after, and the center moves by the gap       --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEditor::EditorCamera::ZoomAt(const CaledonEngine::Vector2f& screenPoint, const CaledonEngine::RectFloat& viewport, float wheelSteps)
{
	const CaledonEngine::Vector2f before = MakeView(viewport).ScreenToWorldPoint(screenPoint);
	SetZoom(m_zoom * std::pow(kZoomStep, wheelSteps));
	const CaledonEngine::Vector2f after = MakeView(viewport).ScreenToWorldPoint(screenPoint);
	m_center += before - after;
}

/*---------------------------------------------------------------------------------------------------
| --- Frame: Centers on an area and zooms so it fits the viewport with a margin (the F key). An --- |
| ---        area smaller than kMinFrameSize (one object's position) frames that much instead   --- |
---------------------------------------------------------------------------------------------------*/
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

/*-----------------------------------------------------------------
| --- GetCenter: Returns the world point at the view's center --- |
-----------------------------------------------------------------*/
const CaledonEngine::Vector2f& CaledonEditor::EditorCamera::GetCenter() const noexcept
{
	return m_center;
}

/*--------------------------------------------------------------
| --- SetCenter: Sets the world point at the view's center --- |
--------------------------------------------------------------*/
void CaledonEditor::EditorCamera::SetCenter(const CaledonEngine::Vector2f& center)
{
	m_center = center;
}

/*--------------------------------------------
| --- GetZoom: Returns the magnification --- |
--------------------------------------------*/
float CaledonEditor::EditorCamera::GetZoom() const noexcept
{
	return m_zoom;
}

/*----------------------------------------------------------------------------------
| --- SetZoom: Sets the magnification (clamped to kMinZoom..kMaxZoom; NaN = 1) --- |
----------------------------------------------------------------------------------*/
void CaledonEditor::EditorCamera::SetZoom(float zoom)
{
	m_zoom = std::isfinite(zoom) ? std::clamp(zoom, kMinZoom, kMaxZoom) : 1.0f;
}

/*--------------------------------------------------------------------
| --- GetPixelsPerUnit: Returns the screen pixels per world unit --- |
--------------------------------------------------------------------*/
float CaledonEditor::EditorCamera::GetPixelsPerUnit() const noexcept
{
	return kBasePixelsPerUnit * m_zoom;
}

/*---------------------------------------------------------
| --- ToJson: Returns { "center": [x, y], "zoom": z } --- |
---------------------------------------------------------*/
CaledonEngine::Json CaledonEditor::EditorCamera::ToJson() const
{
	CaledonEngine::Json json = CaledonEngine::Json::object();
	json["center"] = CaledonEngine::Json::array({ m_center.x, m_center.y });
	json["zoom"] = m_zoom;
	return json;
}

/*-------------------------------------------------------------------------------------
| --- FromJson: Reads ToJson's object (missing or bad values keep their defaults) --- |
-------------------------------------------------------------------------------------*/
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
