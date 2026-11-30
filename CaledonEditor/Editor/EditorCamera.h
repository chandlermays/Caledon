/*------------------------------
| File: EditorCamera.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "CaledonEngine/Systems/Rendering/Camera/CameraView2D.h"
#include "CaledonEngine/Systems/Serialization/JsonFile.h"
#include "CaledonEngine/Utilities/Geometry/Rect.h"
#include "CaledonEngine/Utilities/Math/Vector2.h"

namespace CaledonEditor
{
	/*-------------------------------------------------------------------------------------------------
	| --- EditorCamera: The Scene view's own camera (not a Component, and never in the scene). It --- |
	| ---               is a world point to look at and a zoom: at zoom 1 one world unit is 100   --- |
	| ---               screen pixels, the default pixels per unit, so sprites show at their size --- |
	| ---               in pixels. Zooming keeps the world point under the cursor still           --- |
	-------------------------------------------------------------------------------------------------*/
	class EditorCamera
	{
	private:
		CaledonEngine::Vector2f m_center;																		// The world point at the view's center
		float m_zoom;																							// The magnification (1 = kBasePixelsPerUnit pixels per unit)

	public:
		static constexpr float kBasePixelsPerUnit = 100.0f;														// Screen pixels per unit at zoom 1 (the default sprite pixels per unit)
		static constexpr float kMinZoom = 0.01f;																// Zoomed out: 1 pixel per unit
		static constexpr float kMaxZoom = 100.0f;																// Zoomed in: 10000 pixels per unit
		static constexpr float kZoomStep = 1.1f;																// How much one wheel notch zooms
		static constexpr float kFrameMargin = 1.25f;															// How much room Frame leaves around what it frames
		static constexpr float kMinFrameSize = 1.0f;															// The smallest area Frame zooms to, in units (a single point frames 1x1)

		EditorCamera();																							// Constructor (the origin at zoom 1)

		void Reset();																							// Looks at the origin at zoom 1
		CaledonEngine::CameraView2D MakeView(const CaledonEngine::RectFloat& viewport) const;					// Returns the view drawn into a viewport (in render target pixels)

		void Pan(const CaledonEngine::Vector2f& screenDelta);													// Moves the view with a mouse drag, so the world follows the cursor
		void ZoomAt(const CaledonEngine::Vector2f& screenPoint, const CaledonEngine::RectFloat& viewport, float wheelSteps);	// Zooms by wheel notches, keeping the world point under screenPoint still
		void Frame(const CaledonEngine::Vector2f& worldMin, const CaledonEngine::Vector2f& worldMax,
			const CaledonEngine::RectFloat& viewport);															// Centers on an area and zooms so it fits, with a margin

		const CaledonEngine::Vector2f& GetCenter() const noexcept;												// Returns the world point at the view's center
		void SetCenter(const CaledonEngine::Vector2f& center);													// Sets the world point at the view's center
		float GetZoom() const noexcept;																			// Returns the magnification
		void SetZoom(float zoom);																				// Sets the magnification (clamped to kMinZoom..kMaxZoom)
		float GetPixelsPerUnit() const noexcept;																// Returns the screen pixels per world unit

		CaledonEngine::Json ToJson() const;																		// Returns { "center": [x, y], "zoom": z }
		void FromJson(const CaledonEngine::Json& json);															// Reads ToJson's object (missing or bad values keep their defaults)
	};
}
