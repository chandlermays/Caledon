/*------------------------------
| File: CameraView2D.cpp
| Author: Chandler Mays
------------------------------*/
#include "CameraView2D.h"

#include <algorithm>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*----------------------------------------------------------------------
| --- Constructor: Constructs the CameraView2D with default values --- |
----------------------------------------------------------------------*/
CaledonEngine::CameraView2D::CameraView2D()
	: m_center{ 0.0f, 0.0f }
	, m_pixelsPerUnit{ 100.0f }
	, m_viewport{ 0.0f, 0.0f, 1.0f, 1.0f }
{
}

/*--------------------------------------------------------------------------------------------
| --- Parameterized Constructor: Constructs a view (the scale is kept above its minimum) --- |
--------------------------------------------------------------------------------------------*/
CaledonEngine::CameraView2D::CameraView2D(const Vector2f& center, float pixelsPerUnit, const RectFloat& viewport)
	: m_center{ center }
	, m_pixelsPerUnit{ std::max(pixelsPerUnit, kMinPixelsPerUnit) }
	, m_viewport{ viewport }
{
}

/*--------------------------------------------------------------------------------------------
| --- Orthographic: A view showing orthographicSize units above and below its center, so --- |
| ---               the viewport's height is 2 x orthographicSize units                  --- |
--------------------------------------------------------------------------------------------*/
CaledonEngine::CameraView2D CaledonEngine::CameraView2D::Orthographic(const Vector2f& center, float orthographicSize, const RectFloat& viewport)
{
	const float halfHeight = std::max(orthographicSize, 0.0001f);
	return CameraView2D{ center, viewport.m_height / (2.0f * halfHeight), viewport };
}

/*-------------------------------------------------------------------------------------------------
| --- Letterbox: The largest rectangle of an aspect (width / height) centered in an area. The --- |
| ---            bars it leaves are above and below (a wider area) or at the sides (a taller) --- |
-------------------------------------------------------------------------------------------------*/
CaledonEngine::RectFloat CaledonEngine::CameraView2D::Letterbox(float outerWidth, float outerHeight, float aspect)
{
	if (outerWidth <= 0.0f || outerHeight <= 0.0f || aspect <= 0.0f)
		return RectFloat{ 0.0f, 0.0f, std::max(outerWidth, 0.0f), std::max(outerHeight, 0.0f) };

	float width = outerWidth;
	float height = outerWidth / aspect;
	if (height > outerHeight)
	{
		height = outerHeight;
		width = outerHeight * aspect;
	}

	return RectFloat{ (outerWidth - width) * 0.5f, (outerHeight - height) * 0.5f, width, height };
}

/*---------------------------------------------------------------------
| --- GetCenter: Returns the world point at the viewport's center --- |
---------------------------------------------------------------------*/
const CaledonEngine::Vector2f& CaledonEngine::CameraView2D::GetCenter() const noexcept
{
	return m_center;
}

/*--------------------------------------------------------------------
| --- GetPixelsPerUnit: Returns the screen pixels per world unit --- |
--------------------------------------------------------------------*/
float CaledonEngine::CameraView2D::GetPixelsPerUnit() const noexcept
{
	return m_pixelsPerUnit;
}

/*--------------------------------------------------------------------
| --- GetViewport: Returns the viewport, in render target pixels --- |
--------------------------------------------------------------------*/
const CaledonEngine::RectFloat& CaledonEngine::CameraView2D::GetViewport() const noexcept
{
	return m_viewport;
}

/*----------------------------------------------------------------------------------------------
| --- WorldToScreenPoint: Converts a world point (+y up) to render target pixels (+y down) --- |
----------------------------------------------------------------------------------------------*/
CaledonEngine::Vector2f CaledonEngine::CameraView2D::WorldToScreenPoint(const Vector2f& worldPoint) const
{
	return Vector2f{
		m_viewport.CenterX() + (worldPoint.x - m_center.x) * m_pixelsPerUnit,
		m_viewport.CenterY() - (worldPoint.y - m_center.y) * m_pixelsPerUnit };
}

/*----------------------------------------------------------------------------------------------
| --- ScreenToWorldPoint: Converts render target pixels (+y down) to a world point (+y up) --- |
----------------------------------------------------------------------------------------------*/
CaledonEngine::Vector2f CaledonEngine::CameraView2D::ScreenToWorldPoint(const Vector2f& screenPoint) const
{
	return Vector2f{
		m_center.x + (screenPoint.x - m_viewport.CenterX()) / m_pixelsPerUnit,
		m_center.y - (screenPoint.y - m_viewport.CenterY()) / m_pixelsPerUnit };
}

/*-----------------------------------------------------------------
| --- WorldToScreenSize: Converts a length in units to pixels --- |
-----------------------------------------------------------------*/
float CaledonEngine::CameraView2D::WorldToScreenSize(float worldSize) const
{
	return worldSize * m_pixelsPerUnit;
}

/*-----------------------------------------------------------------
| --- ScreenToWorldSize: Converts a length in pixels to units --- |
-----------------------------------------------------------------*/
float CaledonEngine::CameraView2D::ScreenToWorldSize(float pixelSize) const
{
	return pixelSize / m_pixelsPerUnit;
}

/*------------------------------------------------------------------------------
| --- GetWorldMin: Returns the bottom-left world corner the viewport shows --- |
------------------------------------------------------------------------------*/
CaledonEngine::Vector2f CaledonEngine::CameraView2D::GetWorldMin() const
{
	return ScreenToWorldPoint(Vector2f{ m_viewport.Left(), m_viewport.Bottom() });
}

/*----------------------------------------------------------------------------
| --- GetWorldMax: Returns the top-right world corner the viewport shows --- |
----------------------------------------------------------------------------*/
CaledonEngine::Vector2f CaledonEngine::CameraView2D::GetWorldMax() const
{
	return ScreenToWorldPoint(Vector2f{ m_viewport.Right(), m_viewport.Top() });
}
