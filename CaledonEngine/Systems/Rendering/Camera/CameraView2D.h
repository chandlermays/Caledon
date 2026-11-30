/*------------------------------
| File: CameraView2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Utilities/Geometry/Rect.h"
#include "Utilities/Math/Vector2.h"

/*---------------------------------------------------------------------------------------------------------
| World space and screen space
| ------------------------------------
| World space is in units with +y up. A sprite is (its pixels / its pixels per unit) units big, so at the
| default 100 pixels per unit a 100x100 shape is 1x1 unit. Rotation is in degrees, counter-clockwise.
|
| Screen space is in pixels of the render target with (0, 0) at the top-left and +y down. A view is the
| only conversion between the two: it flips y, scales by its pixels per unit and centers its world point
| in its viewport. The renderer negates rotations, because SDL turns clockwise on screen.
|
| Both cameras make one: the game's Camera2D (its orthographic size fits the viewport's height) and the
| Editor's Scene view camera (a zoom). An orthographic view of half-height s in a viewport h pixels tall
| has h / (2s) pixels per unit (Unity: "Camera.orthographicSize" -
| https://docs.unity3d.com/ScriptReference/Camera-orthographicSize.html).
---------------------------------------------------------------------------------------------------------*/
namespace CaledonEngine
{
	/*-----------------------------------------------------------------------------------------------
	| --- CameraView2D: What one camera sees, and where it is drawn: the world point at the     --- |
	| ---               viewport's center, how many screen pixels one world unit takes, and the --- |
	| ---               viewport (a rectangle of the render target, in pixels). It converts     --- |
	| ---               points and sizes between world and screen space. It has no rotation yet --- |
	-----------------------------------------------------------------------------------------------*/
	class CameraView2D
	{
	private:
		Vector2f m_center;																						// The world point at the viewport's center
		float m_pixelsPerUnit;																					// Screen pixels per world unit (always above 0)
		RectFloat m_viewport;																					// Where it is drawn in the render target, in pixels (top-left origin)

	public:
		static constexpr float kMinPixelsPerUnit = 0.0001f;														// The smallest scale a view accepts (keeps the conversions finite)

		CameraView2D();																							// Constructor (1x1 viewport, 100 pixels per unit, centered on the origin)
		CameraView2D(const Vector2f& center, float pixelsPerUnit, const RectFloat& viewport);					// Parameterized Constructor

		static CameraView2D Orthographic(const Vector2f& center, float orthographicSize, const RectFloat& viewport);	// A view showing orthographicSize units above and below its center
		static RectFloat Letterbox(float outerWidth, float outerHeight, float aspect);								// The largest rectangle of an aspect (width / height) centered in an area

		const Vector2f& GetCenter() const noexcept;																// Returns the world point at the viewport's center
		float GetPixelsPerUnit() const noexcept;																// Returns the screen pixels per world unit
		const RectFloat& GetViewport() const noexcept;															// Returns the viewport, in render target pixels

		Vector2f WorldToScreenPoint(const Vector2f& worldPoint) const;											// Converts a world point to render target pixels
		Vector2f ScreenToWorldPoint(const Vector2f& screenPoint) const;											// Converts render target pixels to a world point
		float WorldToScreenSize(float worldSize) const;															// Converts a length in units to pixels
		float ScreenToWorldSize(float pixelSize) const;															// Converts a length in pixels to units
		Vector2f GetWorldMin() const;																			// Returns the bottom-left world corner the viewport shows
		Vector2f GetWorldMax() const;																			// Returns the top-right world corner the viewport shows
	};
}
