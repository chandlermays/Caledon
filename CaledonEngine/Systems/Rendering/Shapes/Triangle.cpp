/*------------------------------
| File: Triangle.cpp
| Author: Chandler Mays
------------------------------*/
#include "Triangle.h"

#include "Systems/Rendering/Renderer.h"
#include "Utilities/Geometry/Rect.h"
#include "Utilities/Math/Vector2.h"

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*----------------------------------------------------------------------
| --- Constructor: Constructs a Triangle shape with default values --- |
----------------------------------------------------------------------*/
CaledonEngine::Triangle::Triangle(const Color& color, int width, int height, bool isFilled)
	: Shape{ ShapeType::kTriangle, color, width, height, isFilled }
{ }

/*-------------------------------------------------------------------------------------------------------
| --- Render: Draws the triangle onto the screen using the provided Renderer, mirrored by the flips --- |
-------------------------------------------------------------------------------------------------------*/
void CaledonEngine::Triangle::Render(Renderer* pRenderer, const RectFloat& destRect, const Color& color, float rotation, const Vector2f& origin, bool flipHorizontal, bool flipVertical) const
{
	if (!pRenderer)
		return;

	// The apex is at the top of destRect and the base along the bottom; a vertical flip (negative Y scale) swaps them,
	// and a horizontal flip swaps the base's corners, so the triangle mirrors like a flipped texture would
	const float top = destRect.m_y;
	const float bottom = destRect.m_y + destRect.m_height;
	const float apexY = flipVertical ? bottom : top;
	const float baseY = flipVertical ? top : bottom;
	const float left = flipHorizontal ? destRect.m_x + destRect.m_width : destRect.m_x;
	const float right = flipHorizontal ? destRect.m_x : destRect.m_x + destRect.m_width;

	Vector2f v1 = RotateAround({ destRect.m_x + destRect.m_width / 2.0f, apexY }, origin, rotation);
	Vector2f v2 = RotateAround({ left, baseY }, origin, rotation);
	Vector2f v3 = RotateAround({ right, baseY }, origin, rotation);

	pRenderer->DrawTriangle(v1, v2, v3, color, m_isFilled);
}