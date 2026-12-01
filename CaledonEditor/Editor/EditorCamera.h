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
	/*--------------------------------------------------------------------------------------------------
	| EditorCamera
	| ------------------------------------
	| Role:
	|	Manages the Scene view's camera independently of the Scene's GameObjects and CameraComponents.
	|
	| Responsibility:
	|	Stores the world-space center and zoom level used to construct the Scene view's CameraView2D.
	|	Supports panning, cursor-centered zooming, resetting, and framing world-space bounds within
	|	a viewport while maintaining margins and enforcing zoom limits. Calculates pixels per world
	|	unit from the base reference resolution and current zoom level. Supports JSON serialization
	|	and deserialization of its center and zoom settings, validating loaded values and retaining
	|	defaults when serialized data is missing or invalid.
	--------------------------------------------------------------------------------------------------*/
	class EditorCamera
	{
	private:
		CaledonEngine::Vector2f m_center;																							// World-space point at the center of the Scene view
		float m_zoom;																												// Zoom multiplier applied to the base pixels per unit

	public:
		static constexpr float kBasePixelsPerUnit = 100.0f;																			// Screen pixels per world unit at zoom 1.0
		static constexpr float kMinZoom = 0.01f;																					// Smallest allowed zoom multiplier
		static constexpr float kMaxZoom = 100.0f;																					// Largest allowed zoom multiplier
		static constexpr float kZoomStep = 1.1f;																					// Zoom factor applied per mouse wheel step
		static constexpr float kFrameMargin = 1.25f;																				// Padding multiplier applied to framed bounds
		static constexpr float kMinFrameSize = 1.0f;																				// Smallest world-space extent used when framing

		EditorCamera();																												// Constructor

		void Reset();																												// Restores the default center and zoom
		CaledonEngine::CameraView2D MakeView(const CaledonEngine::RectFloat& viewport) const;										// Builds a CameraView2D for the given viewport

		void Pan(const CaledonEngine::Vector2f& screenDelta);																		// Moves the camera by a screen-space delta
		void ZoomAt(const CaledonEngine::Vector2f& screenPoint, const CaledonEngine::RectFloat& viewport, float wheelSteps);		// Zooms while keeping the world point under the cursor fixed
		void Frame(const CaledonEngine::Vector2f& worldMin, const CaledonEngine::Vector2f& worldMax,								// Centers and zooms the camera to fit world-space bounds in the viewport
			const CaledonEngine::RectFloat& viewport);

		const CaledonEngine::Vector2f& GetCenter() const noexcept;																	// Returns the camera's world-space center
		void SetCenter(const CaledonEngine::Vector2f& center);																		// Sets the camera's world-space center
		float GetZoom() const noexcept;																								// Returns the current zoom multiplier
		void SetZoom(float zoom);																									// Sets the zoom, clamped to limits, or resets it if non-finite
		float GetPixelsPerUnit() const noexcept;																					// Returns screen pixels per world unit at the current zoom

		CaledonEngine::Json ToJson() const;																							// Serializes the center and zoom to JSON
		void FromJson(const CaledonEngine::Json& json);																				// Loads the center and zoom from JSON, keeping defaults for invalid data
	};
}