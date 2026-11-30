/*------------------------------
| File: CameraView2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Utilities/Geometry/Rect.h"
#include "Utilities/Math/Vector2.h"

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| CameraView2D
	| ------------------------------------
	| Role:
	|	Represents a camera's 2D view of the world, defining its world-space center, pixel scale, and
	|	screen-space viewport within a render target.
	|
	| Responsibility:
	|	Stores the information needed to translate between world coordinates (+Y up) and render-target
	|	pixels (+Y down). Provides orthographic view construction, aspect-ratio-preserving letterboxing,
	|	point and size conversions, and the world-space bounds visible through the viewport.
	--------------------------------------------------------------------------------------------------*/
	class CameraView2D
	{
	private:
		Vector2f m_center;																									// The world point at the viewport's center
		float m_pixelsPerUnit;																								// Screen pixels per world unit (always above 0)
		RectFloat m_viewport;																								// Where it is drawn in the render target, in pixels (top-left origin)

	public:
		static constexpr float kMinPixelsPerUnit = 0.0001f;																	// The smallest scale a view accepts (keeps the conversions finite)

		CameraView2D();																										// Constructor (1x1 viewport, 100 pixels per unit, centered on the origin)
		CameraView2D(const Vector2f& center, float pixelsPerUnit, const RectFloat& viewport);								// Parameterized Constructor

		static CameraView2D Orthographic(const Vector2f& center, float orthographicSize, const RectFloat& viewport);		// A view showing orthographicSize units above and below its center
		static RectFloat Letterbox(float outerWidth, float outerHeight, float aspect);										// The largest rectangle of an aspect (width / height) centered in an area

		const Vector2f& GetCenter() const noexcept;																			// Returns the world point at the viewport's center
		float GetPixelsPerUnit() const noexcept;																			// Returns the screen pixels per world unit
		const RectFloat& GetViewport() const noexcept;																		// Returns the viewport, in render target pixels

		Vector2f WorldToScreenPoint(const Vector2f& worldPoint) const;														// Converts a world point to render target pixels
		Vector2f ScreenToWorldPoint(const Vector2f& screenPoint) const;														// Converts render target pixels to a world point
		float WorldToScreenSize(float worldSize) const;																		// Converts a length in units to pixels
		float ScreenToWorldSize(float pixelSize) const;																		// Converts a length in pixels to units
		Vector2f GetWorldMin() const;																						// Returns the bottom-left world corner the viewport shows
		Vector2f GetWorldMax() const;																						// Returns the top-right world corner the viewport shows
	};
}